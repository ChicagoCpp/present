#include "present/core/Preferences.h"

namespace present::core
{
	namespace
	{
		QString const kMicrophone = QStringLiteral("mixer/input");
		QString const kAudioOutput = QStringLiteral("mixer/output");
		QString const kMicLevel = QStringLiteral("mixer/micGain");
		QString const kVideoLevel = QStringLiteral("mixer/mediaGain");
		QString const kRecordShowInput = QStringLiteral("show/recordInput");
		QString const kShowWindowGeometry = QStringLiteral("show/windowGeometry");
		QString const kWindowGeometry = QStringLiteral("mainWindow/geometry");
		QString const kWindowState = QStringLiteral("mainWindow/state");

		/// The name goes beside the ID: "mixer/input" -> "mixer/inputName".
		QString nameKey(QString const& key)
		{
			return key + QStringLiteral("Name");
		}
	} // namespace

	qsizetype findPreferredDevice(QList<AvailableDevice> const& available, PreferredDevice const& preferred)
	{
		if (preferred.isNone())
		{
			return -1;
		}
		for (qsizetype i = 0; i < available.size(); ++i)
		{
			if (!preferred.id.isEmpty() && available[i].id == preferred.id)
			{
				return i;
			}
		}
		// The same device with a new ID (e.g. plugged into another port). Only
		// if the name is unambiguous: two identical headsets could be either.
		qsizetype found = -1;
		for (qsizetype i = 0; i < available.size(); ++i)
		{
			if (!preferred.name.isEmpty() && available[i].name == preferred.name)
			{
				if (found >= 0)
				{
					return -1;
				}
				found = i;
			}
		}
		return found;
	}

	Preferences::Preferences()
		: m_own(std::in_place)
		, m_settings(&*m_own)
	{
	}

	Preferences::Preferences(QSettings& settings)
		: m_settings(&settings)
	{
	}

	std::optional<PreferredDevice> Preferences::device(QString const& key) const
	{
		if (!m_settings->contains(key))
		{
			return std::nullopt;
		}
		return PreferredDevice{.id = m_settings->value(key).toByteArray(),
							   .name = m_settings->value(nameKey(key)).toString()};
	}

	void Preferences::setDevice(QString const& key, PreferredDevice const& device)
	{
		m_settings->setValue(key, device.id);
		m_settings->setValue(nameKey(key), device.name);
	}

	std::optional<PreferredDevice> Preferences::microphone() const
	{
		return device(kMicrophone);
	}

	void Preferences::setMicrophone(PreferredDevice const& device)
	{
		setDevice(kMicrophone, device);
	}

	std::optional<PreferredDevice> Preferences::audioOutput() const
	{
		return device(kAudioOutput);
	}

	void Preferences::setAudioOutput(PreferredDevice const& device)
	{
		setDevice(kAudioOutput, device);
	}

	int Preferences::micLevel() const
	{
		return m_settings->value(kMicLevel, 100).toInt();
	}

	void Preferences::setMicLevel(int percent)
	{
		m_settings->setValue(kMicLevel, percent);
	}

	int Preferences::videoLevel() const
	{
		return m_settings->value(kVideoLevel, 100).toInt();
	}

	void Preferences::setVideoLevel(int percent)
	{
		m_settings->setValue(kVideoLevel, percent);
	}

	bool Preferences::recordShowInput() const
	{
		return m_settings->value(kRecordShowInput, true).toBool();
	}

	void Preferences::setRecordShowInput(bool on)
	{
		m_settings->setValue(kRecordShowInput, on);
	}

	std::optional<QRect> Preferences::showWindowGeometry() const
	{
		QRect const geometry = m_settings->value(kShowWindowGeometry).toRect();
		if (!geometry.isValid())
		{
			return std::nullopt;
		}
		return geometry;
	}

	void Preferences::setShowWindowGeometry(QRect const& geometry)
	{
		m_settings->setValue(kShowWindowGeometry, geometry);
	}

	QByteArray Preferences::mainWindowGeometry() const
	{
		return m_settings->value(kWindowGeometry).toByteArray();
	}

	void Preferences::setMainWindowGeometry(QByteArray const& geometry)
	{
		m_settings->setValue(kWindowGeometry, geometry);
	}

	QByteArray Preferences::mainWindowState() const
	{
		return m_settings->value(kWindowState).toByteArray();
	}

	void Preferences::setMainWindowState(QByteArray const& state)
	{
		m_settings->setValue(kWindowState, state);
	}
} // namespace present::core
