#pragma once

#include <QByteArray>
#include <QList>
#include <QRect>
#include <QSettings>
#include <QString>

#include <optional>

// The user's preferences, remembered from one run to the next with QSettings
// (on Windows the registry, HKEY_CURRENT_USER\Software\ChicagoCpp\present;
// on macOS a .plist; on Linux ~/.config/ChicagoCpp/present.conf). Every key
// present stores is here, so there is one place to see what's kept and to
// change how; nothing else reads or writes QSettings.
//
//   mixer/input, mixer/inputName     the microphone picked in the Audio Mixer
//   mixer/output, mixer/outputName   the mixer's output (a virtual cable)
//   mixer/micGain, mixer/mediaGain   mixer levels, in percent
//   show/recordInput                 record input during shows (InputRecorder)
//   show/windowGeometry              the windowed show's place and size (a QRect)
//   mainWindow/geometry              the editor window's size and place
//   mainWindow/state                 its toolbars and docks

namespace present::core
{
	/// A device the user picked: its system ID, and its name, kept to find it
	/// again if the ID changes (another USB port) and to show it while it's
	/// unplugged. Both empty: the user picked "none" on purpose.
	struct PreferredDevice
	{
		QByteArray id;
		QString name;

		bool isNone() const
		{
			return id.isEmpty() && name.isEmpty();
		}
		friend bool operator==(PreferredDevice const&, PreferredDevice const&) = default;
	};

	/// A device the system has now.
	struct AvailableDevice
	{
		QByteArray id;
		QString name;
	};

	/// Where `preferred` is among `available`: the device with its ID, else the
	/// only one with its name; -1 if neither (it's unplugged, or "none").
	qsizetype findPreferredDevice(QList<AvailableDevice> const& available, PreferredDevice const& preferred);

	class Preferences
	{
	public:
		/// The application's settings (QSettings with the app's organisation
		/// and name, as main() sets them).
		Preferences();
		/// Other settings, e.g. a file of its own in tests.
		explicit Preferences(QSettings& settings);

		/// Nothing until the user picks one, so the system default applies.
		std::optional<PreferredDevice> microphone() const;
		void setMicrophone(PreferredDevice const& device);
		std::optional<PreferredDevice> audioOutput() const;
		void setAudioOutput(PreferredDevice const& device);

		/// Mixer levels in percent (100 = unchanged).
		int micLevel() const;
		void setMicLevel(int percent);
		int videoLevel() const;
		void setVideoLevel(int percent);

		/// On unless turned off.
		bool recordShowInput() const;
		void setRecordShowInput(bool on);

		/// Where the show last was when run in a window (its client area, in
		/// virtual-desktop coordinates); nothing until one has been run.
		std::optional<QRect> showWindowGeometry() const;
		void setShowWindowGeometry(QRect const& geometry);

		/// QMainWindow::saveGeometry() and saveState(); empty until first saved.
		QByteArray mainWindowGeometry() const;
		void setMainWindowGeometry(QByteArray const& geometry);
		QByteArray mainWindowState() const;
		void setMainWindowState(QByteArray const& state);

	private:
		std::optional<PreferredDevice> device(QString const& key) const;
		void setDevice(QString const& key, PreferredDevice const& device);

		std::optional<QSettings> m_own;
		QSettings* m_settings;
	};
} // namespace present::core
