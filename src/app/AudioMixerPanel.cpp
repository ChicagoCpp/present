#include "AudioMixerPanel.h"

#include "present/media/AudioMixer.h"

#include <QAudioDevice>
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMediaDevices>
#include <QProgressBar>
#include <QRegularExpression>
#include <QSettings>
#include <QSlider>

namespace present::app
{
	namespace
	{
		QAudioDevice findDevice(QList<QAudioDevice> const& devices, QByteArray const& id)
		{
			for (QAudioDevice const& device : devices)
			{
				if (device.id() == id)
				{
					return device;
				}
			}
			return {};
		}

		/// Fills `combo` with `devices` (plus an optional "none" entry) and selects
		/// `wantedId`; returns whether it was found.
		bool fillDevices(
			QComboBox* combo, QList<QAudioDevice> const& devices, QByteArray const& wantedId,
			QString const& noneLabel)
		{
			combo->clear();
			if (!noneLabel.isEmpty())
			{
				combo->addItem(noneLabel, QByteArray());
			}
			for (QAudioDevice const& device : devices)
			{
				combo->addItem(device.description(), device.id());
			}
			int const index = combo->findData(wantedId);
			combo->setCurrentIndex(index >= 0 ? index : (noneLabel.isEmpty() ? -1 : 0));
			return index >= 0;
		}

		QSlider* gainSlider()
		{
			auto* slider = new QSlider(Qt::Horizontal);
			slider->setRange(0, 200); // percent
			slider->setValue(100);
			slider->setToolTip(QObject::tr("0% = muted, 100% = unchanged, 200% = doubled"));
			return slider;
		}

		QProgressBar* meter()
		{
			auto* bar = new QProgressBar;
			bar->setRange(0, 100);
			bar->setTextVisible(false);
			bar->setMaximumHeight(10);
			return bar;
		}

		QWidget* row(QWidget* a, QWidget* b)
		{
			auto* widget = new QWidget;
			auto* layout = new QHBoxLayout(widget);
			layout->setContentsMargins(0, 0, 0, 0);
			layout->addWidget(a, 2);
			layout->addWidget(b, 1);
			return widget;
		}
	} // namespace

	AudioMixerPanel::AudioMixerPanel(media::AudioMixer* mixer, QWidget* parent)
		: QWidget(parent)
		, m_mixer(mixer)
		, m_enabled(new QCheckBox(tr("Send mix to output")))
		, m_input(new QComboBox)
		, m_output(new QComboBox)
		, m_micGain(gainSlider())
		, m_mediaGain(gainSlider())
		, m_micMeter(meter())
		, m_mediaMeter(meter())
		, m_outputMeter(meter())
		, m_message(new QLabel)
	{
		m_message->setWordWrap(true);
		m_message->setTextFormat(Qt::PlainText);
		m_output->setToolTip(
			tr("Pick the playback end of a virtual cable (e.g. \"CABLE Input\"), then choose\n"
			   "its recording end as the microphone in Zoom / Meet / Teams."));

		auto* layout = new QFormLayout(this);
		layout->addRow(m_enabled);
		layout->addRow(tr("Microphone"), m_input);
		layout->addRow(tr("Mic level"), row(m_micGain, m_micMeter));
		layout->addRow(tr("Video level"), row(m_mediaGain, m_mediaMeter));
		layout->addRow(tr("Output"), m_output);
		layout->addRow(tr("Mix"), m_outputMeter);
		layout->addRow(m_message);

		QSettings settings;
		m_micGain->setValue(settings.value("mixer/micGain", 100).toInt());
		m_mediaGain->setValue(settings.value("mixer/mediaGain", 100).toInt());
		m_mixer->setMicGain(m_micGain->value() / 100.0f);
		m_mixer->setMediaGain(m_mediaGain->value() / 100.0f);
		refreshDevices();

		auto* devices = new QMediaDevices(this);
		connect(devices, &QMediaDevices::audioInputsChanged, this, &AudioMixerPanel::refreshDevices);
		connect(devices, &QMediaDevices::audioOutputsChanged, this, &AudioMixerPanel::refreshDevices);

		connect(
			m_input, &QComboBox::currentIndexChanged, this,
			[this]
			{
				if (!m_refreshing)
				{
					applyDevices();
				}
			});
		connect(
			m_output, &QComboBox::currentIndexChanged, this,
			[this]
			{
				if (!m_refreshing)
				{
					applyDevices();
				}
			});
		connect(
			m_micGain, &QSlider::valueChanged, this,
			[this](int value)
			{
				m_mixer->setMicGain(value / 100.0f);
				saveSettings();
			});
		connect(
			m_mediaGain, &QSlider::valueChanged, this,
			[this](int value)
			{
				m_mixer->setMediaGain(value / 100.0f);
				saveSettings();
			});
		connect(
			m_enabled, &QCheckBox::toggled, this,
			[this](bool on)
			{
				if (!on)
				{
					m_mixer->stop();
					updateWarning();
					return;
				}
				applyDevices();
				if (!m_mixer->start())
				{
					// error() has put the reason in m_message
					QSignalBlocker block(m_enabled);
					m_enabled->setChecked(false);
				}
			});
		connect(
			m_mixer, &media::AudioMixer::runningChanged, this,
			[this]
			{
				QSignalBlocker block(m_enabled);
				m_enabled->setChecked(m_mixer->isRunning());
			});
		connect(
			m_mixer, &media::AudioMixer::error, this,
			[this](QString const& message) { m_message->setText(message); });
		connect(m_mixer, &media::AudioMixer::levelsChanged, this, &AudioMixerPanel::updateLevels);
	}

	void AudioMixerPanel::refreshDevices()
	{
		m_refreshing = true;
		QSettings settings;
		QByteArray const inputId =
			m_input->count() ? m_input->currentData().toByteArray()
							 : settings.value("mixer/input", QMediaDevices::defaultAudioInput().id())
								   .toByteArray();
		QByteArray outputId = m_output->count() ? m_output->currentData().toByteArray()
												: settings.value("mixer/output").toByteArray();

		QList<QAudioDevice> const outputs = QMediaDevices::audioOutputs();
		if (outputId.isEmpty())
		{
			// First run: guess a virtual cable by name, never the speakers.
			static QRegularExpression const virtualName(
				QStringLiteral("cable input|virtual|loopback|null|blackhole|present"),
				QRegularExpression::CaseInsensitiveOption);
			for (QAudioDevice const& device : outputs)
			{
				if (virtualName.match(device.description()).hasMatch())
				{
					outputId = device.id();
					break;
				}
			}
		}
		fillDevices(m_input, QMediaDevices::audioInputs(), inputId, tr("(none: video only)"));
		fillDevices(m_output, outputs, outputId, {});
		m_refreshing = false;
		applyDevices();
	}

	void AudioMixerPanel::applyDevices()
	{
		m_mixer->setInputDevice(
			findDevice(QMediaDevices::audioInputs(), m_input->currentData().toByteArray()));
		m_mixer->setOutputDevice(
			findDevice(QMediaDevices::audioOutputs(), m_output->currentData().toByteArray()));
		saveSettings();
		updateWarning();
	}

	void AudioMixerPanel::updateWarning()
	{
		QAudioDevice const output = m_mixer->outputDevice();
		if (output.isNull())
		{
			m_message->setText(
				tr("No output chosen. Install a virtual audio cable (e.g. VB-Audio Virtual Cable on "
				   "Windows, a PipeWire null sink on Linux, BlackHole on macOS) and pick it here."));
		}
		else if (output == QMediaDevices::defaultAudioOutput())
		{
			m_message->setText(
				tr("This output is your default speakers: you'd hear your own microphone. Pick "
				   "a virtual cable instead."));
		}
		else
		{
			m_message->setText(
				tr("In the meeting app, choose the other end of \"%1\" as the microphone. Use "
				   "headphones, or the mic will pick up the video from your speakers too.")
					.arg(output.description()));
		}
	}

	void AudioMixerPanel::updateLevels()
	{
		m_micMeter->setValue(int(m_mixer->micLevel() * 100));
		m_mediaMeter->setValue(int(m_mixer->mediaLevel() * 100));
		m_outputMeter->setValue(int(m_mixer->outputLevel() * 100));
	}

	void AudioMixerPanel::saveSettings() const
	{
		QSettings settings;
		settings.setValue("mixer/input", m_input->currentData().toByteArray());
		settings.setValue("mixer/output", m_output->currentData().toByteArray());
		settings.setValue("mixer/micGain", m_micGain->value());
		settings.setValue("mixer/mediaGain", m_mediaGain->value());
	}
} // namespace present::app
