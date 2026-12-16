/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDM_DIAGRAM_GLYPHS_H
#define MDM_DIAGRAM_GLYPHS_H

#include <QPainter>
#include <algorithm>
#include "mdmchangeregister.h"

namespace Mdm
{

inline QColor migrationTableStatusColor(MigrationTableStatus status)
{
	return QColor(status == MigrationTableStatus::New ? "#237653" : "#626870");
}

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

inline void paintLetterGlyph(QPainter *painter, const QRectF &bounds, const QColor &ink, QChar letter, bool filled = false)
{
	painter->save();
	painter->setPen(QPen(ink, 1));
	painter->setBrush(filled ? QBrush(ink) : QBrush(Qt::NoBrush));
	painter->drawRoundedRect(bounds, 2, 2);
	if(filled)
		painter->setPen(ink.lightness() > 127 ? Qt::black : Qt::white);
	auto font = painter->font();
	font.setBold(true);
	font.setPixelSize(std::max(1, qRound(bounds.height() * 0.83)));
	painter->setFont(font);
	painter->drawText(bounds, Qt::AlignCenter, QString(letter));
	painter->restore();
}

inline void paintTranslationGlyph(QPainter *painter, const QRectF &bounds, const QColor &ink, bool enabled)
{
	paintLetterGlyph(painter, bounds, ink, QLatin1Char('L'), enabled);
}

inline void paintFoldCatalogGlyph(QPainter *painter, const QRectF &bounds, const QColor &ink)
{
	painter->save();
	painter->setPen(QPen(ink, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	const QPointF tip(bounds.left() + bounds.width() * 0.18, bounds.center().y());
	const double wing = bounds.height() * 0.23;
	painter->drawLine(tip, QPointF(bounds.right() - bounds.width() * 0.18, tip.y()));
	painter->drawPolyline(QPolygonF{tip + QPointF(wing, -wing), tip, tip + QPointF(wing, wing)});
	painter->restore();
}

inline void paintRegisterGlyph(QPainter *painter, const QRectF &bounds, const QColor &ink)
{
	painter->save();
	painter->setPen(QPen(ink, 1));
	painter->setBrush(Qt::NoBrush);
	const auto icon = bounds.adjusted(1.5, 1, -1.5, -1);
	painter->drawRoundedRect(icon, 1, 1);
	const double spine = icon.left() + icon.width() * 0.27;
	painter->drawLine(QPointF(spine, icon.top()), QPointF(spine, icon.bottom()));
	for(int line = 1; line <= 3; ++line)
	{
		const double y = icon.top() + icon.height() * line / 4;
		painter->drawLine(QPointF(spine + 1.5, y), QPointF(icon.right() - 1.5, y));
	}
	painter->restore();
}

inline void paintNamespaceGlyph(QPainter *painter, const QRectF &bounds, const QColor &ink)
{
	painter->save();
	painter->setPen(QPen(ink, 1));
	painter->setBrush(Qt::NoBrush);
	const auto icon = bounds.adjusted(1, 2, -1, -2);
	const double shoulder = icon.left() + icon.width() * 0.42;
	painter->drawPolygon(QPolygonF{icon.bottomLeft(), icon.topLeft(), QPointF(shoulder, icon.top()),
								 QPointF(shoulder + 1.5, icon.top() + 2), QPointF(icon.right(), icon.top() + 2),
								 icon.bottomRight()});
	painter->restore();
}

}

#endif
