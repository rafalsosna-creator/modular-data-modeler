/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDM_DIAGRAM_GLYPHS_H
#define MDM_DIAGRAM_GLYPHS_H

#include <QPainter>
#include <algorithm>

namespace Mdm
{

inline void paintCatalogGlyph(QPainter *painter, const QRectF &bounds, const QColor &ink, bool enumeration)
{
	painter->save();
	painter->setPen(QPen(ink, 1));
	painter->setBrush(Qt::NoBrush);
	const auto icon = bounds.adjusted(1, 1, -1, -1);
	if(!enumeration)
		painter->drawRect(icon);
	for(int line = 1; line <= 3; ++line)
	{
		const double y = icon.top() + line * icon.height() / 4;
		if(enumeration)
			painter->drawPoint(QPointF(icon.left(), y));
		painter->drawLine(QPointF(icon.left() + icon.width() * 0.3, y), QPointF(icon.right() - 1, y));
	}
	painter->restore();
}

inline void paintTranslationGlyph(QPainter *painter, const QRectF &bounds, const QColor &ink, bool enabled)
{
	painter->save();
	painter->setPen(QPen(ink, 1));
	painter->setBrush(enabled ? QBrush(ink) : QBrush(Qt::NoBrush));
	painter->drawRoundedRect(bounds, 2, 2);
	if(enabled)
		painter->setPen(ink.lightness() > 127 ? Qt::black : Qt::white);
	auto font = painter->font();
	font.setBold(true);
	font.setPixelSize(std::max(1, qRound(bounds.height() * 0.83)));
	painter->setFont(font);
	painter->drawText(bounds, Qt::AlignCenter, QStringLiteral("L"));
	painter->restore();
}

}

#endif
