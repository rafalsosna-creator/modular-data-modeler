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

MdmConstraintMarkers::MdmConstraintMarkers(QGraphicsItem *parent) : QGraphicsItem(parent)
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
	const auto ink = BaseObjectView::getFontStyle(Attributes::TableName).foreground().color();
	const auto highlight = BaseObjectView::getBorderStyle(Attributes::ObjSelection).color();
	const auto background = ObjectsScene::getCanvasColor();
	painter->save();
	painter->setRenderHint(QPainter::Antialiasing);
	for(const auto &marker : markers)
	{
		const bool active = marker.constraint == hovered;
		if(!marker.row.isEmpty())
		{
			painter->setFont(textFont());
			if(active)
			{
				auto wash = highlight;
				wash.setAlpha(70);
				painter->fillRect(marker.row, wash);
			}
			painter->setPen(ink);
			const auto type = (~marker.constraint->getConstraintType()).toUpper();
			const double type_width = painter->fontMetrics().horizontalAdvance(type);
			const auto text = marker.row.adjusted(marker.badge.right() - marker.row.left() + 2 * spacing(), 0, -2 * spacing(), 0);
			painter->drawText(text.adjusted(0, 0, -type_width - 2 * spacing(), 0), Qt::AlignVCenter | Qt::AlignLeft, marker.constraint->getName());
			painter->drawText(text, Qt::AlignVCenter | Qt::AlignRight, type);
		}
		painter->setPen(active ? highlight : ink);
		painter->setBrush(active ? highlight : background);
		painter->drawEllipse(marker.badge);
		painter->setPen(active ? background : ink);
		painter->setFont(numberFont());
		painter->drawText(marker.badge, Qt::AlignCenter, QString::number(marker.number));
	}
	painter->restore();
}
