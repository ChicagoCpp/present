#pragma once

#include "present/core/Markup.h"

#include <QObject>
#include <QString>

namespace present::app
{
	/// core/Markup.h for QML, as the singleton Markup (import Present.Text):
	/// used to type marked-up text in a character at a time.
	class MarkupHelper : public QObject
	{
		Q_OBJECT

	public:
		using QObject::QObject;

		Q_INVOKABLE int visibleLength(QString const& markup) const
		{
			return core::visibleLength(markup);
		}

		Q_INVOKABLE QString visiblePrefix(QString const& markup, int count) const
		{
			return core::visiblePrefix(markup, count);
		}
	};
} // namespace present::app
