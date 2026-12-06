#pragma once

#include <QString>
#include <QStringView>

// Text with HTML markup, as bullets use (Qt's rich text subset: <b>, <i>, <u>,
// <s>, <font color="..." face="..." size="...">, <span style="color: ...;
// font-size: ...px">, <br>, entities such as &amp; and &lt;).

namespace present::core
{
	/// The number of characters `markup` shows: tags don't count, and an
	/// entity (&amp;) counts as one.
	int visibleLength(QStringView markup);

	/// The start of `markup` that shows its first `count` characters, with
	/// all the tags before them (for typing text in, a character at a time).
	/// Tags left open are closed by the rich text reader.
	QString visiblePrefix(QStringView markup, int count);
} // namespace present::core
