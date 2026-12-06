#include "present/core/ImageDisplay.h"

namespace present::core
{
	QUrl imageAt(ImageDisplay const& display, std::vector<BulletList> const& lists, int step)
	{
		// The latest bullet shown by `step` with a picture; of two at the same
		// step, the later one.
		QUrl image = display.image;
		int imageStep = -1;
		for (size_t i = 0; i < lists.size(); ++i)
		{
			if (display.list && *display.list != int(i))
			{
				continue;
			}
			for (Bullet const& bullet : lists[i].items)
			{
				if (!bullet.image.isEmpty() && bullet.step <= step && bullet.step >= imageStep)
				{
					image = bullet.image;
					imageStep = bullet.step;
				}
			}
		}
		if (image.isRelative() && !display.folder.isEmpty())
		{
			return display.folder.resolved(image);
		}
		return image;
	}

	QVariantMap toVariant(ImageDisplay const& display, std::vector<BulletList> const& lists, int step)
	{
		return {
			{QStringLiteral("bounds"), display.bounds.toRectF()},
			{QStringLiteral("fit"), imageFitName(display.fit)},
			{QStringLiteral("image"), imageAt(display, lists, step).toString()},
			{QStringLiteral("transition"), toVariant(display.change)},
			{QStringLiteral("panel"), toVariant(display.panel)},
		};
	}
} // namespace present::core
