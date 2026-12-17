/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#include "mdmconstraintmarkers.h"
#include "baseobjectview.h"
#include "constraint.h"
#include "objectsscene.h"
#include <QFontMetricsF>
#include <QPainter>
#include <algorithm>

namespace
{

QFont numberFont()
{
	auto font = MdmConstraintMarkers::textFont();
	if(font.pointSizeF() > 0)
		font.setPointSizeF(font.pointSizeF() * 0.78);
	else if(font.pixelSize() > 0)
		font.setPixelSize(std::max(1, qRound(font.pixelSize() * 0.78)));
	return font;
}

}

MdmConstraintMarkers::MdmConstraintMarkers(QGraphicsItem *parent, bool on_canvas) :
	QGraphicsItem(parent), on_canvas(on_canvas)
{
	setZValue(5);
	setAcceptedMouseButtons(Qt::NoButton);
}

QFont MdmConstraintMarkers::textFont()
{
	auto font = BaseObjectView::getFontStyle(Attributes::Label).font();
	font.setItalic(false);
	font.setWeight(QFont::Normal);
	return font;
}

double MdmConstraintMarkers::spacing()
{
	return 3 * std::max(0.5, BaseObjectView::getFontFactor()) * BaseObjectView::getScreenDpiFactor();
}

double MdmConstraintMarkers::kindWidth()
{
	const QFontMetricsF metrics(textFont());
	return std::max({metrics.horizontalAdvance("SC"), metrics.horizontalAdvance("AC"),
					 metrics.horizontalAdvance("AU"), metrics.horizontalAdvance("AE")});
}

double MdmConstraintMarkers::diameter(int largest)
{
	QFontMetricsF metrics(numberFont());
	return std::max(metrics.height(), metrics.horizontalAdvance(QString::number(largest))) + spacing();
}

void MdmConstraintMarkers::setMarkers(std::vector<Marker> items)
{
	prepareGeometryChange();
	markers = std::move(items);
	bounds = {};
	for(const auto &marker : markers)
		bounds = bounds.united(marker.badge).united(marker.row);
	if(!markers.empty())
		bounds.adjust(-1, -1, 1, 1);
	setVisible(!markers.empty());
	update();
}

Constraint *MdmConstraintMarkers::constraintAt(const QPointF &scene_position) const
{
	const auto point = mapFromScene(scene_position);
	for(const auto &marker : markers)
		if(marker.badge.contains(point) || marker.row.contains(point))
			return marker.constraint;
	return nullptr;
}

QRectF MdmConstraintMarkers::boundingRect() const
{
	return bounds;
}

void MdmConstraintMarkers::paint(QPainter *painter, const QStyleOptionGraphicsItem *, QWidget *)
{
	const auto *diagram = qobject_cast<const ObjectsScene *>(scene());
	const auto *hovered = diagram ? diagram->mdmHoveredConstraint() : nullptr;
	const auto ink = BaseObjectView::getFontStyle(Attributes::Column).foreground().color();
	const auto background = ObjectsScene::getCanvasColor();
	const auto gap = spacing();
	const auto kind_width = kindWidth();
	painter->save();
	painter->setRenderHint(QPainter::Antialiasing);
	for(const auto &marker : markers)
	{
		const bool active = marker.constraint == hovered;
		painter->setPen(marker.ink.isValid() ? marker.ink : ink);
		if(!marker.row.isEmpty())
		{
			painter->setFont(textFont());
			const auto text = marker.row.adjusted(marker.badge.right() - marker.row.left() + 2 * gap, 0, -2 * gap, 0);
			const auto details = text.adjusted(0, 0, -kind_width - 2 * gap, 0);
			const auto preset_width = marker.preset.isEmpty() ? 0 : QFontMetricsF(textFont()).horizontalAdvance(marker.preset) + 2 * gap;
			painter->drawText(details.adjusted(0, 0, -preset_width, 0), Qt::AlignVCenter | Qt::AlignLeft, marker.name);
			painter->drawText(details, Qt::AlignVCenter | Qt::AlignRight, marker.preset);
			painter->drawText(text, Qt::AlignVCenter | Qt::AlignRight, marker.kind);
		}
		if(on_canvas)
			painter->fillRect(marker.badge, background);
		if(active)
		{
			painter->setBrush(Qt::NoBrush);
			painter->drawEllipse(marker.badge);
		}
		painter->setFont(numberFont());
		painter->drawText(marker.badge, Qt::AlignCenter, QString::number(marker.number));
	}
	painter->restore();
}
