/*
# PostgreSQL Database Modeler (pgModeler)
#
# (c) Copyright 2006-2026 - Raphael Araújo e Silva <raphael@pgmodeler.io>
#
# DEVELOPMENT, MAINTENANCE AND COMMERCIAL DISTRIBUTION BY:
# Nullptr Labs Software e Tecnologia LTDA <contact@nullptrlabs.io>
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation version 3.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# The complete text of GPLv3 is at LICENSE file on source code root directory.
# Also, you can get the complete GNU General Public License at <http://www.gnu.org/licenses/>
*/

#include "tabletitleview.h"
#include "schema.h"
#include "tag.h"
#include "physicaltable.h"
#include "databasemodel.h"
#include "mdm.h"
#include <algorithm>

TableTitleView::TableTitleView() : BaseObjectView(nullptr)
{
	schema_name=new QGraphicsSimpleTextItem;
	schema_name->setZValue(1);

	obj_name=new QGraphicsSimpleTextItem;
	obj_name->setZValue(1);

	box=new RoundedRectItem;
	box->setRoundedCorners(RoundedRectItem::TopLeftCorner | RoundedRectItem::TopRightCorner);
	box->setZValue(0);
}

TableTitleView::~TableTitleView()
{
	delete schema_name;
	delete obj_name;
	delete box;
}

void TableTitleView::configureObject(BaseGraphicObject *object, bool foldable_catalog)
{
	QTextCharFormat fmt;
	QString name_attrib, schema_name_attrib, title_color_attrib;
	QPen pen;
	Schema *schema=nullptr;
	QFont font;
	Tag *tag=nullptr;
	PhysicalTable *table = dynamic_cast<PhysicalTable *>(object);
	auto *module_table = dynamic_cast<Table *>(object);

	//Raises an error if the object related to the title is not allocated
	if(!object)
		throw Exception(ErrorCode::OprNotAllocatedObject, PGM_FUNC, PGM_FILE, PGM_LINE);

	//Raises an error if the object is invalid
	if(!BaseTable::isBaseTable(object->getObjectType()))
		throw Exception(ErrorCode::OprObjectInvalidType, PGM_FUNC, PGM_FILE, PGM_LINE);

	schema=dynamic_cast<Schema *>(object->getSchema());
	tag=dynamic_cast<BaseTable *>(object)->getTag();

	if(object->getObjectType()==ObjectType::View && !tag)
	{
		name_attrib=Attributes::ViewName;
		schema_name_attrib=Attributes::ViewSchemaName;
		title_color_attrib=Attributes::ViewTitle;
	}
	else if(object->getObjectType()==ObjectType::ForeignTable && !tag)
	{
		name_attrib=Attributes::ForeignTableName;
		schema_name_attrib=Attributes::ForeignTableSchemaName;
		title_color_attrib=Attributes::ForeignTableTitle;
	}
	else
	{
		name_attrib=Attributes::TableName;
		schema_name_attrib=Attributes::TableSchemaName;
		title_color_attrib=Attributes::TableTitle;
	}

	fmt=font_config[schema_name_attrib];
	font=fmt.font();
	schema_name->setFont(font);

	if(!tag)
		schema_name->setBrush(fmt.foreground());
	else
		schema_name->setBrush(tag->getElementColor(schema_name_attrib, ColorId::FillColor1));

	/* Views and foreign tables keep their schema qualifier when the schema
	 * rectangle is hidden, including when segmentation is active. */
	if(module_table || (schema->isRectVisible() && schema->getDatabase() &&
		 dynamic_cast<DatabaseModel *>(schema->getDatabase())->getSegmentationMode() ==
		 DatabaseModel::NoSegmentation))
		schema_name->setText({});
	else
	{
		if(compact_view && !schema->getAlias().isEmpty())
			schema_name->setText(schema->getAlias() + ".");
		else
			schema_name->setText(schema->getName() + ".");
	}

	fmt=font_config[name_attrib];
	font=fmt.font();

	obj_name->setFont(font);
	QString label = compact_view && !object->getAlias().isEmpty() ? object->getAlias() : object->getName();
	auto *translated_owner = Mdm::translationOwner(module_table);
	if(const auto module = Mdm::describe(translated_owner ? translated_owner : module_table))
		label += QStringLiteral(" [%1]").arg(module->mnemonic.toLower());
	obj_name->setText(label);

	if(!tag)
	{
		obj_name->setBrush(fmt.foreground());
		box->setBrush(this->getFillStyle(title_color_attrib));
	}
	else
	{
		obj_name->setBrush(tag->getElementColor(name_attrib, ColorId::FillColor1));
		box->setBrush(tag->getFillStyle(title_color_attrib));
	}

	pen=this->getBorderStyle(title_color_attrib);

	if(tag)
		pen.setColor(tag->getElementColor(title_color_attrib, ColorId::BorderColor));

	if(object->getObjectType()==ObjectType::View ||
		 (table && table->isPartition()))
		pen.setStyle(Qt::DashLine);

	box->setPen(pen);

	const auto name_bounds = obj_name->boundingRect();
	const auto qualifier_bounds = schema_name->boundingRect();
	const double icon_size = name_bounds.height() * 0.68;
	const bool can_translate = Mdm::canTranslate(module_table);
	translation_present = can_translate && Mdm::languageExtensionOf(module_table);
	fold_control = foldable_catalog ? QRectF(0, 0, icon_size, icon_size) : QRectF();
	translation_control = can_translate ? QRectF(0, 0, icon_size, icon_size) : QRectF();
	const double side_padding = HorizSpacing +
			(static_cast<int>(can_translate) + static_cast<int>(foldable_catalog)) * (icon_size + 2 * HorizSpacing);
	resizeTitle(name_bounds.width() + qualifier_bounds.width() + 2 * side_padding,
				std::max(name_bounds.height(), qualifier_bounds.height()) + 2 * VertSpacing);
}

void TableTitleView::resizeTitle(double width, double height)
{
	double py = height / 1.5;

	box->setPos(0,0);
	box->setRect(QRectF(0,0, width, height));

	if(schema_name->text().isEmpty())
		obj_name->setPos((box->boundingRect().width() - obj_name->boundingRect().width())/2.0, py);
	else
	{
		schema_name->setPos((box->boundingRect().width() - (schema_name->boundingRect().width() + obj_name->boundingRect().width()))/2.0, py);
		obj_name->setPos(schema_name->pos().x() + schema_name->boundingRect().width(), py);
	}

	this->bounding_rect.setSize(QSizeF(box->boundingRect().width(), box->boundingRect().height()));
	double right = width - 2 * HorizSpacing;
	if(!fold_control.isEmpty())
	{
		fold_control.moveCenter(QPointF(right - fold_control.width() / 2, height / 2));
		right = fold_control.left() - 2 * HorizSpacing;
	}
	if(!translation_control.isEmpty())
		translation_control.moveCenter(QPointF(right - translation_control.width() / 2, height / 2));
}

bool TableTitleView::catalogFoldControlAt(const QPointF &scene_position) const
{
	return !fold_control.isEmpty() && fold_control.adjusted(-2, -2, 2, 2).contains(mapFromScene(scene_position));
}

bool TableTitleView::translationControlAt(const QPointF &scene_position) const
{
	return !translation_control.isEmpty() && translation_control.contains(mapFromScene(scene_position));
}

void TableTitleView::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
	box->paint(painter, option, widget);

	painter->setFont(schema_name->font());
	painter->setPen(schema_name->brush().color());
	painter->drawText(schema_name->pos(), schema_name->text());

	painter->setFont(obj_name->font());
	painter->setPen(obj_name->brush().color());
	painter->drawText(obj_name->pos(), obj_name->text());

	if(!fold_control.isEmpty())
	{
		const auto center = fold_control.center();
		const double size = fold_control.width();
		painter->save();
		painter->setPen(QPen(obj_name->brush().color(), 1.25, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
		painter->setBrush(Qt::NoBrush);
		painter->drawLine(QPointF(fold_control.left(), center.y() - size * 0.35),
						  QPointF(fold_control.left(), center.y() + size * 0.35));
		painter->drawPolyline(QPolygonF{center + QPointF(size * 0.15, -size * 0.28),
									   center - QPointF(size * 0.16, 0),
									   center + QPointF(size * 0.15, size * 0.28)});
		painter->drawLine(center - QPointF(size * 0.16, 0), QPointF(fold_control.right(), center.y()));
		painter->restore();
	}
	if(!translation_control.isEmpty())
	{
		painter->save();
		const auto ink = obj_name->brush().color();
		painter->setPen(QPen(ink, 1));
		painter->setBrush(translation_present ? QBrush(ink) : QBrush(Qt::NoBrush));
		painter->drawRoundedRect(translation_control, 2, 2);
		if(translation_present)
			painter->setPen(ink.lightness() > 127 ? Qt::black : Qt::white);
		auto font = obj_name->font();
		font.setBold(true);
		if(font.pointSizeF() > 0)
			font.setPointSizeF(font.pointSizeF() * 0.75);
		painter->setFont(font);
		painter->drawText(translation_control, Qt::AlignCenter, QStringLiteral("L"));
		painter->restore();
	}
}
