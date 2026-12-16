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
#include "mdmdiagramglyphs.h"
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

void TableTitleView::configureObject(BaseGraphicObject *object)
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

	const bool external = Mdm::isExternal(object);
	obj_name->setFont(font);
	obj_name->setText(!external && compact_view && !object->getAlias().isEmpty() ? object->getAlias() : object->getName());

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
	module_type = ModuleSymbol::None;
	if(module_table && !external)
	{
		const auto name = module_table->getName();
		if(Mdm::isNamespace(module_table))
			module_type = ModuleSymbol::Namespace;
		else if(Mdm::isLanguageExtension(module_table))
			module_type = ModuleSymbol::Translation;
		else if(Mdm::describe(module_table))
		{
			if(Mdm::isDictionary(module_table))
				module_type = name.endsWith("_e") ? ModuleSymbol::Enum : ModuleSymbol::Dictionary;
			else
				module_type = name.endsWith("_r") ? ModuleSymbol::Register : ModuleSymbol::Business;
		}
	}
	const bool show_symbol = module_type != ModuleSymbol::None;
	module_symbol = show_symbol ? QRectF(0, 0, icon_size, icon_size) : QRectF();
	const double controls_width = show_symbol ? icon_size + 2 * HorizSpacing : 0;
	resizeTitle(name_bounds.width() + qualifier_bounds.width() + 4 * HorizSpacing + controls_width,
				std::max(name_bounds.height(), qualifier_bounds.height()) + 2 * VertSpacing);
}

void TableTitleView::resizeTitle(double width, double height)
{
	double py = height / 1.5;

	box->setPos(0,0);
	box->setRect(QRectF(0,0, width, height));

	schema_name->setPos(2 * HorizSpacing, py);
	obj_name->setPos(schema_name->pos().x() + schema_name->boundingRect().width(), py);

	this->bounding_rect.setSize(QSizeF(box->boundingRect().width(), box->boundingRect().height()));
	const double right = width - 2 * HorizSpacing;
	if(!module_symbol.isEmpty())
		module_symbol.moveCenter(QPointF(right - module_symbol.width() / 2, height / 2));
}

bool TableTitleView::nameAt(const QPointF &scene_position) const
{
	// The text items are painted here using pos() as the baseline, without adding them to the scene.
	return QFontMetricsF(obj_name->font()).boundingRect(obj_name->text()).translated(obj_name->pos())
			.contains(mapFromScene(scene_position));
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

	const auto ink = obj_name->brush().color();
	switch(module_type)
	{
		case ModuleSymbol::Business:
			Mdm::paintLetterGlyph(painter, module_symbol, ink, QLatin1Char('B'));
			break;
		case ModuleSymbol::Dictionary:
		case ModuleSymbol::Enum:
			Mdm::paintCatalogGlyph(painter, module_symbol, ink, module_type == ModuleSymbol::Enum);
			break;
		case ModuleSymbol::Register:
			Mdm::paintRegisterGlyph(painter, module_symbol, ink);
			break;
		case ModuleSymbol::Namespace:
			Mdm::paintNamespaceGlyph(painter, module_symbol, ink);
			break;
		case ModuleSymbol::Translation:
			Mdm::paintTranslationGlyph(painter, module_symbol, ink, false);
			break;
		case ModuleSymbol::None:
			break;
	}
}
