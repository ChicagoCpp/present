#pragma once

#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;
class QProgressBar;
class QSlider;

namespace present::media
{
	class AudioMixer;
} // namespace present::media

namespace present::app
{
	/// Controls for the AudioMixer: which microphone, which output (the virtual
	/// cable feeding the conferencing app's mic), levels, and on/off. Choices are
	/// remembered between runs.
	class AudioMixerPanel : public QWidget
	{
		Q_OBJECT

	public:
		explicit AudioMixerPanel(media::AudioMixer* mixer, QWidget* parent = nullptr);

	private:
		void refreshDevices();
		void applyDevices();
		void updateWarning();
		void updateLevels();
		void saveSettings() const;

		media::AudioMixer* m_mixer;
		QCheckBox* m_enabled = nullptr;
		QComboBox* m_input = nullptr;
		QComboBox* m_output = nullptr;
		QSlider* m_micGain = nullptr;
		QSlider* m_mediaGain = nullptr;
		QProgressBar* m_micMeter = nullptr;
		QProgressBar* m_mediaMeter = nullptr;
		QProgressBar* m_outputMeter = nullptr;
		QLabel* m_message = nullptr;
		bool m_refreshing = false;
	};
} // namespace present::app
