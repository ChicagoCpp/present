#include "AudioMixerPanel.h"

#include "present/core/Preferences.h"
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

		/// Marks the item for a remembered device that isn't plugged in.
		constexpr int kMissingRole = Qt::UserRole + 1;

		QList<core::AvailableDevice> available(QList<QAudioDevice> const& devices)
		{
			QList<core::AvailableDevice> result;
			for (QAudioDevice const& device : devices)
			{
				result.append({.id = device.id(), .name = device.description()});
			}
			return result;
		}

		/// Fills `combo` with `devices` (after a "none" entry, if `noneLabel`)
		/// and selects the user's `preferred` device, or `fallbackId` if they
		/// haven't picked one. A preferred device that isn't plugged in is listed
		/// as "not connected" and selected, so the choice isn't lost; the mixer
		/// gets no device for it until it's back.
		void fillDevices(QComboBox* combo, QList<QAudioDevice> const& devices,
						 std::optional<core::PreferredDevice> const& preferred, QByteArray const& fallbackId,
						 QString const& noneLabel)
		{
			combo->clear();
			if (!noneLabel.isEmpty())
			{
				combo->addItem(noneLabel, QByteArray());
			}
			int const first = combo->count();
			for (QAudioDevice const& device : devices)
			{
				combo->addItem(device.description(), device.id());
			}
			int const none = noneLabel.isEmpty() ? -1 : 0;
			if (!preferred)
			{
				int const index = combo->findData(fallbackId);
				combo->setCurrentIndex(index >= 0 ? index : none);
				return;
			}
			if (preferred->isNone())
			{
				combo->setCurrentIndex(none);
				return;
			}
			if (qsizetype const index = core::findPreferredDevice(available(devices), *preferred); index >= 0)
			{
				combo->setCurrentIndex(first + int(index));
				return;
			}
			combo->addItem(QObject::tr("%1 (not connected)")
							   .arg(preferred->name.isEmpty() ? QObject::tr("Your device") : preferred->name),
						   preferred->id);
			combo->setItemData(combo->count() - 1, true, kMissingRole);
			combo->setCurrentIndex(combo->count() - 1);
		}

		/// What's picked in `combo`, as a preference ("none": both empty).
		core::PreferredDevice picked(QComboBox const* combo)
		{
			QByteArray const id = combo->currentData().toByteArray();
			return {.id = id, .name = id.isEmpty() ? QString() : combo->currentText()};
		}

		bool pickedIsMissing(QComboBox const* combo)
		{
			return combo->currentData(kMissingRole).toBool();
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

		core::Preferences const preferences;
		m_micGain->setValue(preferences.micLevel());
		m_mediaGain->setValue(preferences.videoLevel());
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
		// Remembered only when the user picks (activated), never when the list
		// is refilled: an unplugged device mustn't replace their choice.
		connect(
			m_input, &QComboBox::activated, this,
			[this]
			{
				if (!pickedIsMissing(m_input))
				{
					core::Preferences().setMicrophone(picked(m_input));
				}
			});
		connect(
			m_output, &QComboBox::activated, this,
			[this]
			{
				if (!pickedIsMissing(m_output))
				{
					core::Preferences().setAudioOutput(picked(m_output));
				}
			});
		connect(
			m_micGain, &QSlider::valueChanged, this,
			[this](int value)
			{
				m_mixer->setMicGain(value / 100.0f);
				core::Preferences().setMicLevel(value);
			});
		connect(
			m_mediaGain, &QSlider::valueChanged, this,
			[this](int value)
			{
				m_mixer->setMediaGain(value / 100.0f);
				core::Preferences().setVideoLevel(value);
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
		core::Preferences preferences;
		std::optional<core::PreferredDevice> const microphone = preferences.microphone();
		std::optional<core::PreferredDevice> const output = preferences.audioOutput();

		QList<QAudioDevice> const outputs = QMediaDevices::audioOutputs();
		QByteArray outputId;
		if (!output)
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
		fillDevices(m_input, QMediaDevices::audioInputs(), microphone, QMediaDevices::defaultAudioInput().id(),
					tr("(none: video only)"));
		fillDevices(m_output, outputs, output, outputId, {});
		// A remembered device found again under a new ID (another USB port):
		// remember the new ID, so the name isn't needed next time.
		if (microphone && !microphone->isNone() && !pickedIsMissing(m_input) && picked(m_input).id != microphone->id)
		{
			preferences.setMicrophone(picked(m_input));
		}
		if (output && !pickedIsMissing(m_output) && picked(m_output).id != output->id)
		{
			preferences.setAudioOutput(picked(m_output));
		}
		m_refreshing = false;
		applyDevices();
	}

	void AudioMixerPanel::applyDevices()
	{
		m_mixer->setInputDevice(
			findDevice(QMediaDevices::audioInputs(), m_input->currentData().toByteArray()));
		m_mixer->setOutputDevice(
			findDevice(QMediaDevices::audioOutputs(), m_output->currentData().toByteArray()));
		updateWarning();
	}

	void AudioMixerPanel::updateWarning()
	{
		QAudioDevice const output = m_mixer->outputDevice();
		if (pickedIsMissing(m_input) || pickedIsMissing(m_output))
		{
			QComboBox const* missing = pickedIsMissing(m_input) ? m_input : m_output;
			m_message->setText(tr("\"%1\" is your choice but isn't plugged in; it'll be used as soon as it is.")
								   .arg(missing->currentText().remove(tr(" (not connected)"))));
		}
		else if (output.isNull())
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

} // namespace present::app
