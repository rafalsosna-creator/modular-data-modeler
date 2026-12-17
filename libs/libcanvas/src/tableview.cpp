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

#include "tableview.h"
#include "mdm.h"
#include "baserelationship.h"
#include "mdmconstraintmarkers.h"
#include "mdmdiagramglyphs.h"
#include "databasemodel.h"
#include "objectsscene.h"
#include "utilsns.h"
#include <algorithm>

class MdmModuleFooter : public RoundedRectItem
{
public:
	explicit MdmModuleFooter(QGraphicsItem *parent) : RoundedRectItem(parent)
	{
		setRoundedCorners(RectCorners(BottomLeftCorner | BottomRightCorner));
		setAcceptedMouseButtons(Qt::NoButton);
		setZValue(3);
	}

	QString mnemonic, external_label;
	QRectF catalog, translation, root_visibility, status_bounds;
	Mdm::MigrationTableStatus status = Mdm::MigrationTableStatus::Existing;
	bool translation_present = false;

	QRectF textBounds() const
	{
		const double inset = 2 * MdmConstraintMarkers::spacing();
		return boundingRect().adjusted(inset, 0, -inset, 0);
	}

	void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override
	{
		RoundedRectItem::paint(painter, option, widget);
		const auto style = BaseObjectView::getFontStyle(Attributes::TableName);
		const auto ink = style.foreground().color();
		painter->save();
		painter->setFont(style.font());
		painter->setPen(ink);
		const auto text_bounds = textBounds();
		painter->drawText(text_bounds, Qt::AlignVCenter | Qt::AlignLeft, mnemonic);
		if(!status_bounds.isEmpty())
		{
			painter->setPen(Qt::NoPen);
			painter->setBrush(Mdm::migrationTableStatusColor(status));
			painter->drawRoundedRect(status_bounds, 4, 4);
			painter->setPen(Qt::white);
			painter->drawText(status_bounds, Qt::AlignCenter, Mdm::migrationTableStatusLabel(status));
			painter->setPen(ink);
		}
		if(!external_label.isEmpty())
		{
			auto font = style.font();
			font.setItalic(true);
			painter->setFont(font);
			painter->drawText(text_bounds, Qt::AlignVCenter | Qt::AlignRight, external_label);
		}
		if(!catalog.isEmpty())
			Mdm::paintFoldCatalogGlyph(painter, catalog, ink);
		if(!translation.isEmpty())
			Mdm::paintTranslationGlyph(painter, translation, ink, translation_present);
		if(!root_visibility.isEmpty())
		{
			const auto &eye = root_visibility;
			const auto center = eye.center();
			QPainterPath outline;
			outline.moveTo(eye.left(), center.y());
			outline.quadTo(center.x(), eye.top(), eye.right(), center.y());
			outline.quadTo(center.x(), eye.bottom(), eye.left(), center.y());
			painter->setBrush(Qt::NoBrush);
			painter->drawPath(outline);
			painter->drawEllipse(center, eye.width() / 8, eye.height() / 8);
		}
		painter->restore();
	}
};

namespace
{
// The markers paint the constraint text and badges. The row participates in ordinary table-child selection.
class ConstraintRowView final : public TableObjectView
{
public:
	ConstraintRowView(Constraint *constraint, QGraphicsItem *parent, const QRectF &rect) : TableObjectView(constraint)
	{
		bounding_rect.setSize(rect.size());
		setPos(rect.topLeft());
		setAcceptedMouseButtons(Qt::NoButton);
		setParentItem(parent);
	}

	void configureObjectSelection() override {}

	void paint(QPainter *painter, const QStyleOptionGraphicsItem *, QWidget *) override
	{
		if(hasFakeSelection())
		{
			painter->save();
			painter->setBrush(getFillStyle(Attributes::ObjSelection));
			painter->setPen(getBorderStyle(Attributes::ObjSelection));
			painter->drawRoundedRect(boundingRect().adjusted(1, 1, -1, -1), 4, 4);
			painter->restore();
		}
	}
};
}

TableView::TableView(PhysicalTable *table) : BaseTableView(table)
{
	mdm_footer = new MdmModuleFooter(this);
	constraint_panel = new RoundedRectItem(this);
	constraint_panel->setRoundedCorners(RoundedRectItem::NoCorners);
	constraint_panel->setZValue(2);
	constraint_panel->setPen(Qt::NoPen);
	constraint_border = new QGraphicsPathItem(constraint_panel);
	constraint_border->setAcceptedMouseButtons(Qt::NoButton);
	constraint_markers = new MdmConstraintMarkers(this);
	connect(table, &PhysicalTable::s_objectModified, this, &TableView::configureObject);
	if(Mdm::isRootHidden(dynamic_cast<Table *>(table)) || Mdm::isLanguageExtension(dynamic_cast<Table *>(table)))
		setVisible(false);
	this->configureObject();
}

QVariant TableView::itemChange(GraphicsItemChange change, const QVariant &value)
{
	if(change == ItemVisibleChange && value.toBool())
	{
		auto *table = dynamic_cast<Table *>(getUnderlyingObject());
		if(catalog_hidden || Mdm::isRootHidden(table) || Mdm::isLanguageExtension(table))
			return false;
	}
	return BaseTableView::itemChange(change, value);
}

bool TableView::InlineCatalog::operator==(const InlineCatalog &other) const
{
	return catalog == other.catalog && relationship == other.relationship && column == other.column &&
			label == other.label && mandatory == other.mandatory && enumeration == other.enumeration && translated == other.translated;
}

void TableView::setCatalogPresentation(TableView *owner, TableView *parent, std::vector<InlineCatalog> rows, bool show_on_canvas)
{
	const bool translated = Mdm::languageExtensionOf(dynamic_cast<Table *>(getUnderlyingObject()));
	const bool folded = parent != nullptr;
	if(catalog_owner == owner && catalog_hidden == folded && catalog_parent == parent &&
			inline_catalogs == rows && translation_present == translated)
		return;

	const bool visibility_changed = catalog_hidden != folded;
	catalog_owner = owner;
	catalog_hidden = folded;
	translation_present = translated;
	catalog_parent = parent;
	inline_catalogs = std::move(rows);
	pending_geom_update = true;
	if(visibility_changed)
		setVisible(!parent && show_on_canvas);
	if(pending_geom_update && isVisible())
	{
		configureObject();
		pending_geom_update = false;
	}
}

TableView::CatalogControl TableView::catalogControlAt(const QPointF &scene_position)
{
	if(footerCatalogControlAt(scene_position))
		return {this, nullptr};
	for(auto *item : columns->childItems())
	{
		auto *row = static_cast<TableObjectView *>(item);
		if(!row->isVisible() || !row->isInlineCatalogRow())
			continue;
		const auto *descriptor = row->getChildObject(TableObjectView::ObjDescriptor);
		const bool marker_hit = descriptor->boundingRect().translated(descriptor->pos()).contains(row->mapFromScene(scene_position));
		const bool translation_hit = row->inlineTranslationControlAt(scene_position);
		if(!marker_hit && !translation_hit && !row->inlineCatalogIconAt(scene_position))
			continue;
		const auto column = row->getUnderlyingObject()->getName();
		for(const auto &catalog : inline_catalogs)
			if(catalog.column == column && catalog.catalog && catalog.relationship)
				return marker_hit ? CatalogControl{nullptr, catalog.relationship} : CatalogControl{catalog.catalog, nullptr, translation_hit};
	}
	return {};
}

bool TableView::footerCatalogControlAt(const QPointF &scene_position) const
{
	return mdm_footer->isVisible() && mdm_footer->catalog.contains(mdm_footer->mapFromScene(scene_position));
}

bool TableView::rootVisibilityControlAt(const QPointF &scene_position) const
{
	return mdm_footer->isVisible() && mdm_footer->root_visibility.contains(mdm_footer->mapFromScene(scene_position));
}

void TableView::refreshRootVisibility()
{
	auto *table = static_cast<Table *>(getUnderlyingObject());
	auto *diagram = qobject_cast<ObjectsScene *>(scene());
	setVisible(!Mdm::isRootHidden(table) && (!diagram || diagram->isLayersActive(getLayers())) &&
			   (!table->isFadedOut() || opacity() > 0));
	if(diagram)
		diagram->refreshModuleMemberships();
}

bool TableView::translationControlAt(const QPointF &scene_position) const
{
	return mdm_footer->isVisible() && mdm_footer->translation.contains(mdm_footer->mapFromScene(scene_position));
}

bool TableView::migrationStatusControlAt(const QPointF &scene_position) const
{
	return mdm_footer->isVisible() && mdm_footer->status_bounds.contains(mdm_footer->mapFromScene(scene_position));
}

TableObjectView *TableView::columnRowAt(const QPointF &scene_position) const
{
	if(!sceneBoundingRect().contains(scene_position))
		return nullptr;
	for(auto *item : columns->childItems())
	{
		auto *row = static_cast<TableObjectView *>(item);
		const auto y = row->mapFromScene(scene_position).y();
		if(row->isVisible() && y >= row->boundingRect().top() && y <= row->boundingRect().bottom())
			return row;
	}
	return nullptr;
}

TableObjectView *TableView::selectableRowAt(const QPointF &scene_position) const
{
	if(auto *constraint = constraint_markers->constraintAt(scene_position))
		for(auto *row : constraint_rows)
			if(row->getUnderlyingObject() == constraint)
				return row;
	if(auto *column = columnRowAt(scene_position))
		return column;
	for(auto *item : ext_attribs->childItems())
		if(auto *row = dynamic_cast<TableObjectView *>(item); row && row->isVisible() &&
				dynamic_cast<Constraint *>(row->getUnderlyingObject()) && row->contains(row->mapFromScene(scene_position)))
			return row;
	return nullptr;
}

void TableView::hoverMoveEvent(QGraphicsSceneHoverEvent *event)
{
	if(!Mdm::describe(dynamic_cast<Table *>(getUnderlyingObject())))
	{
		BaseTableView::hoverMoveEvent(event);
		return;
	}
	auto *row = columnRowAt(event->scenePos());
	setToolTip(row ? row->toolTip() : table_tooltip);
}

bool TableView::catalogIconAt(const QPointF &scene_position) const
{
	if(footerCatalogControlAt(scene_position))
		return true;
	const auto *row = columnRowAt(scene_position);
	return row && row->isInlineCatalogRow() &&
			(row->inlineCatalogIconAt(scene_position) || row->inlineTranslationControlAt(scene_position));
}

bool TableView::moduleNameAt(const QPointF &scene_position) const
{
	return title->nameAt(scene_position);
}

bool TableView::moduleMnemonicAt(const QPointF &scene_position) const
{
	if(!mdm_footer->isVisible() || mdm_footer->mnemonic.isEmpty())
		return false;
	const QFontMetricsF metrics(getFontStyle(Attributes::TableName).font());
	const auto bounds = mdm_footer->textBounds();
	const QRectF label(bounds.left(), bounds.center().y() - metrics.height() / 2,
					   metrics.horizontalAdvance(mdm_footer->mnemonic), metrics.height());
	return label.contains(mdm_footer->mapFromScene(scene_position));
}

std::vector<std::pair<Constraint *, int>> TableView::constraintNumbers(const std::vector<Column *> &columns) const
{
	std::vector<std::pair<Constraint *, int>> numbers;
	for(size_t index = 0; index < diagram_constraints.size(); ++index)
	{
		const auto &entry = diagram_constraints[index];
		if(std::any_of(columns.cbegin(), columns.cend(), [&entry](Column *column) { return entry.columns.contains(column); }))
			numbers.emplace_back(entry.constraint, static_cast<int>(index + 1));
	}
	return numbers;
}

Qt::Edges TableView::resizeEdgesAt(const QPointF &scene_position, double tolerance)
{
	const auto bounds = sceneBoundingRect();
	const double horizontal = std::min(tolerance, bounds.width() / 3);
	const double vertical = std::min(tolerance, bounds.height() / 3);
	if(!isVisible() || !isEnabled() || getUnderlyingObject()->isProtected() ||
			translationControlAt(scene_position) || migrationStatusControlAt(scene_position) || catalogIconAt(scene_position) ||
			!bounds.adjusted(-horizontal, -vertical, horizontal, vertical).contains(scene_position))
		return {};

	const auto inside = bounds.adjusted(horizontal * 0.65, vertical * 0.65, -horizontal * 0.65, -vertical * 0.65);
	Qt::Edges edges;
	if(scene_position.x() <= inside.left())
		edges |= Qt::LeftEdge;
	else if(scene_position.x() >= inside.right())
		edges |= Qt::RightEdge;
	if(scene_position.y() <= inside.top())
		edges |= Qt::TopEdge;
	else if(scene_position.y() >= inside.bottom())
		edges |= Qt::BottomEdge;
	return edges;
}

void TableView::configureObject()
{
	PhysicalTable *table = dynamic_cast<PhysicalTable *>(this->getUnderlyingObject());
	auto *module = dynamic_cast<Table *>(table);
	auto *database = dynamic_cast<DatabaseModel *>(table->getDatabase());
	const auto migration_status = database ? database->getChangeRegister().tableStatus(module) : Mdm::MigrationTableStatus::Existing;
	const auto drafts = database ? database->getChangeRegister().columnDrafts(module) : QHash<unsigned, bool>();

	if(!BaseGraphicObject::isUpdatesEnabled() ||
			(!pending_geom_update &&
			 mdm_footer->status == migration_status &&
			 column_drafts == drafts &&
			 !curr_hash_code.isEmpty() &&
			 (curr_hash_code == table->getHashCode())))
		return;

	curr_hash_code = table->getHashCode();
	const auto &catalog_columns = Mdm::catalogColumns(module);
	const bool complete_catalog = !catalog_columns.isEmpty() &&
			std::all_of(catalog_columns.cbegin(), catalog_columns.cend(), [module](const auto &name) { return module->getColumn(name); });
	const auto *physical_columns = table->getObjectList(ObjectType::Column);
	const bool hide_standard_catalog_constraints = complete_catalog &&
		(isCatalogFoldable() || std::any_of(physical_columns->cbegin(), physical_columns->cend(), [&](auto *object) {
			auto *column = static_cast<Column *>(object);
			const auto name = column->getName();
			return !catalog_columns.contains(name) && !Mdm::isAuditColumn(name) &&
				!module->isConstraintRefColumn(column, ConstraintType::PrimaryKey) &&
				!module->isConstraintRefColumn(column, ConstraintType::ForeignKey);
		}));
	auto constraints = Mdm::diagramConstraints(module);
	if(hide_standard_catalog_constraints)
	{
		const auto *name_key = Mdm::standardDictionaryUnique(module, "name");
		const auto *ordinal_key = Mdm::standardDictionaryUnique(module, "ordinal");
		constraints.erase(std::remove_if(constraints.begin(), constraints.end(), [&](const auto &entry) {
			return entry.constraint == name_key || entry.constraint == ordinal_key;
		}), constraints.end());
	}
	const bool numbers_changed = !std::equal(diagram_constraints.cbegin(), diagram_constraints.cend(),
			constraints.cbegin(), constraints.cend(), [](const auto &previous, const auto &current) {
		return previous.constraint == current.constraint && previous.columns == current.columns;
	});
	diagram_constraints = std::move(constraints);
	if(numbers_changed)
		emit s_constraintNumbersChanged();

	/* If the table isn't visible we abort the current configuration
	 * and mark its geometry update as pending so in the next call to
	 * setVisible(true) the geometry can be updated (see BaseObjectView::itemChange()) */
	if(!this->isVisible())
	{
		pending_geom_update = true;
		return;
	}
	column_drafts = drafts;

	int i, count, obj_idx;
	double width=0, px=0, cy=0, old_width=0, old_height=0;
	unsigned start_col = 0, end_col = 0, start_ext = 0, end_ext = 0;
	QPen pen;
	TableObjectView *col_item=nullptr;
	QList<QGraphicsItem *> subitems;
	QList<TableObjectView *> col_items;
	TableObject *tab_obj=nullptr;
	QGraphicsItemGroup *groups[]={ columns, ext_attribs };
	RoundedRectItem *bodies[]={ body, ext_attribs_body };
	std::vector<TableObject *> tab_objs, columns, ext_tab_objs;
	QStringList atribs, tag_attribs = { Attributes::TableBody, Attributes::TableExtBody };
	Tag *tag=table->getTag();
	BaseTable::CollapseMode collapse_mode = table->getCollapseMode();
	std::vector<ObjectType> ext_types = BaseObject::getChildObjectTypes(table->getObjectType());
	bool has_col_pag = false, has_ext_pag = false;

	if(table->getObjectType() == ObjectType::Table)
		atribs.append({ Attributes::TableBody, Attributes::TableExtBody });
	else
		atribs.append({ Attributes::ForeignTableBody, Attributes::ForeignTableExtBody });

	// Clear the selected children objects vector since we'll (re)configure the whole table
	sel_child_obj_view = nullptr;
	clearChildrenSelection();
	qDeleteAll(constraint_rows);
	constraint_rows.clear();
	conn_points.clear();

	//Configures the table title
	title->configureObject(table);

	// We store the columns in a separated vector in order to paginate them (if enabled)
	columns.assign(table->getObjectList(ObjectType::Column)->begin(),
								 table->getObjectList(ObjectType::Column)->end());
	const auto module_info = Mdm::describe(module);
	const bool external = Mdm::isExternal(module);
	const bool mdm_table = module_info.has_value() || external;
	attribs_toggler->setVisible(!mdm_table);
	const double badge_size = MdmConstraintMarkers::diameter(diagramConstraintCount());
	const double badge_gap = MdmConstraintMarkers::spacing();
	double badge_min_width = 0;
	std::vector<MdmConstraintMarkers::Marker> markers;
	const bool hide_keys_and_constraints = Mdm::isNamespace(module) || Mdm::describe(module).has_value() || Mdm::translationOwner(module);
	if(hide_keys_and_constraints)
	{
		std::vector<Constraint *> keys;
		module->getForeignKeys(keys, true);
		if(auto *primary = module->getPrimaryKey())
			keys.push_back(primary);
		QSet<TableObject *> key_columns;
		for(auto *key : keys)
			for(auto *column : key->getColumns(Constraint::SourceCols))
				key_columns.insert(column);
		columns.erase(std::remove_if(columns.begin(), columns.end(), [&](auto *column) {
			return key_columns.contains(column) || Mdm::isAuditColumn(column->getName());
		}), columns.end());
	}
	QHash<TableObject *, const InlineCatalog *> inline_columns;
	for(const auto &catalog : inline_catalogs)
		if(catalog.catalog && catalog.relationship)
			if(auto *fk = table->getColumn(catalog.column))
				inline_columns.insert(fk, &catalog);

	// We store the extended attributes in a separated vector in order to paginate them (if enabled)
	for(auto &type : ext_types)
	{
		if(type == ObjectType::Column || (type == ObjectType::Constraint ? hide_keys_and_constraints : mdm_table))
			continue;

		for(auto *object : *table->getObjectList(type))
			ext_tab_objs.push_back(object);
	}

	has_col_pag = !mdm_table && configurePaginationParams(BaseTable::AttribsSection, columns.size(), start_col, end_col);

	has_ext_pag = !mdm_table && configurePaginationParams(BaseTable::ExtAttribsSection,
																						collapse_mode != BaseTable::ExtAttribsCollapsed ? ext_tab_objs.size() : 0,
																						start_ext, end_ext);

	attribs_toggler->setHasExtAttributes(!hide_ext_attribs && !ext_tab_objs.empty());

	px=0;
	old_width=this->bounding_rect.width();
	old_height=this->bounding_rect.height();

	for(obj_idx=0; obj_idx < 2; obj_idx++)
	{
		tab_objs.clear();

		if(obj_idx==0)
		{
			if(collapse_mode != BaseTable::AllAttribsCollapsed)
			{
				if(table->isPaginationEnabled() && has_col_pag)
					tab_objs.assign(columns.begin() + start_col, columns.begin() + end_col);
				else
					tab_objs.assign(columns.begin(), columns.end());
			}
			for(const auto &catalog : inline_catalogs)
				if(auto *fk = table->getColumn(catalog.column); inline_columns.contains(fk))
					tab_objs.push_back(fk);
		}
		else
		{
			if(!hide_ext_attribs && collapse_mode == BaseTable::NotCollapsed)
			{
				if(table->isPaginationEnabled() && has_ext_pag)
					tab_objs.assign(ext_tab_objs.begin() + start_ext, ext_tab_objs.begin() + end_ext);
				else
					tab_objs.assign(ext_tab_objs.begin(), ext_tab_objs.end());
			}
		}

		//Gets the subitems of the current group
		subitems=groups[obj_idx]->childItems();
		groups[obj_idx]->moveBy(-groups[obj_idx]->scenePos().x(),
														-groups[obj_idx]->scenePos().y());
		count=tab_objs.size();
		groups[obj_idx]->setVisible(count > 0);
		bodies[obj_idx]->setVisible(count > 0);

		for(i=0; i < count; i++)
		{
			tab_obj=tab_objs.at(i);

			//Reusing the subitem if it was allocated before
			if(!subitems.isEmpty() && i < subitems.size())
			{
				col_item=dynamic_cast<TableObjectView *>(subitems[i]);
				col_item->setSourceObject(tab_obj);
				col_item->moveBy(-col_item->scenePos().x(),-col_item->scenePos().y());
			}
			else
				col_item=new TableObjectView(tab_obj);

			//Configures the item and set its position
			const auto *catalog = inline_columns.value(tab_obj);
			col_item->setInlineCatalogLabel(catalog ? catalog->label : QString(), catalog && catalog->enumeration,
										  catalog && catalog->translated, catalog ? catalog->relationship.data() : nullptr);
			col_item->configureObject();
			const auto draft = drafts.constFind(tab_obj->getObjectId());
			col_item->setMigrationStatus(obj_idx == 0 && draft != drafts.cend() ?
										 std::optional<bool>(*draft) : std::nullopt, badge_size);
			col_item->moveBy(HorizSpacing, (i * col_item->boundingRect().height()) + VertSpacing);

			/* Calculates the width of the name + type of the object. This is used to align all
			the constraint labels on table */
			width=col_item->getChildObject(TableObjectView::ObjDescriptor)->boundingRect().width() +
						col_item->getChildObject(TableObjectView::NameLabel)->boundingRect().width() + (5 * HorizSpacing);

			if(px < width)
				px=width;

			col_items.push_back(col_item);
		}

		//Destroy the unused items
		i=subitems.size()-1;
		while(i > count-1)
		{
			col_item=dynamic_cast<TableObjectView *>(subitems[i]);
			groups[obj_idx]->removeFromGroup(col_item);
			delete col_item;
			i--;
		}

		//Set all items position
		while(!col_items.isEmpty())
		{
			col_item=dynamic_cast<TableObjectView *>(col_items.front());
			groups[obj_idx]->removeFromGroup(col_item);
			col_items.pop_front();

			//Positioning the type label
			const auto *label = static_cast<QGraphicsSimpleTextItem *>(col_item->getChildObject(TableObjectView::NameLabel));
			const double type_x = mdm_table && obj_idx == 0 ? label->pos().x() + label->boundingRect().width() +
														QFontMetricsF(label->font()).horizontalAdvance(QLatin1Char(' ')) : px;
			col_item->setChildObjectXPos(TableObjectView::TypeLabel, type_x);

			//Positioning the constraints label
			col_item->setChildObjectXPos(TableObjectView::ConstrAliasLabel,
																	 type_x + (col_item->getChildObject(TableObjectView::TypeLabel)->boundingRect().width() * 1.05));
			if(obj_idx == 0)
			{
				const auto count = (mdm_table ? constraintNumbers({static_cast<Column *>(col_item->getUnderlyingObject())}).size() : 0) +
					drafts.contains(col_item->getUnderlyingObject()->getObjectId());
				if(count)
					badge_min_width = std::max(badge_min_width,
							col_item->boundingRect().width() + count * (badge_size + badge_gap) + 2 * badge_gap);
			}

			groups[obj_idx]->addToGroup(col_item);
		}
	}

	const auto constraint_font = MdmConstraintMarkers::textFont();
	const QFontMetricsF constraint_metrics(constraint_font);
	const auto name_font = getFontStyle(Attributes::TableName).font();
	const QFontMetricsF name_metrics(name_font);
	const auto mnemonic = module_info ? module_info->mnemonic.toLower() : QString();
	const auto external_label = external ? tr("External") : QString();
	auto external_font = name_font;
	external_font.setItalic(true);
	const double external_width = external ? QFontMetricsF(external_font).horizontalAdvance(external_label) + 2 * badge_gap : 0;
	const bool show_catalog = mdm_table && isCatalogFoldable() && !external;
	const bool show_translation = mdm_table && Mdm::canTranslate(module);
	const bool show_root_visibility = Mdm::isRootModule(module);
	const bool translated = show_translation && Mdm::languageExtensionOf(module);
	const double icon_size = constraint_metrics.height() * 0.75;
	const bool show_status = migration_status != Mdm::MigrationTableStatus::Existing;
	const bool show_footer = mdm_table || show_status;
	const double footer_icons_width = (show_catalog + show_translation + show_root_visibility) * (icon_size + 2 * badge_gap);
	double status_width = 0;
	if(show_status)
	{
		for(auto status : {Mdm::MigrationTableStatus::New, Mdm::MigrationTableStatus::Draft, Mdm::MigrationTableStatus::InheritedDraft})
			status_width = std::max(status_width, name_metrics.horizontalAdvance(Mdm::migrationTableStatusLabel(status)));
		status_width += 4 * badge_gap;
	}
	const double footer_width = show_footer ? name_metrics.horizontalAdvance(mnemonic) + 4 * badge_gap +
		external_width + footer_icons_width +
		(show_status ? status_width + 2 * badge_gap : 0) : 0;
	double panel_width = 0;
	const double kind_width = MdmConstraintMarkers::kindWidth();
	for(const auto &entry : diagram_constraints)
		panel_width = std::max(panel_width, 2 + 10 * badge_gap + badge_size + kind_width +
										  constraint_metrics.horizontalAdvance(entry.name) +
										  constraint_metrics.horizontalAdvance(Mdm::constraintPresetLabel(entry.preset)));
	const auto requested_size = table->getDiagramLayout().table_size;
	// An explicit size change (resize, undo or redo) replaces the previous bounds.
	const bool retain_size = mdm_table && requested_size == last_layout_size;
	width = std::max({calculateWidth(), requested_size.width(), panel_width, badge_min_width, footer_width});
	const bool width_retained = retain_size && old_width > width;
	if(width_retained)
		width = old_width;

	//Resizes the title using the new width
	title->resizeTitle(width, title->boundingRect().height());

	//Resizes the columns/extended attributes using the new width
	for(obj_idx=0; obj_idx < 2; obj_idx++)
	{
		bodies[obj_idx]->setRect(QRectF(0,0, width, groups[obj_idx]->boundingRect().height() + (2 * VertSpacing)));
		pen=this->getBorderStyle(atribs[obj_idx]);

		if(table->isPartition())
		  pen.setStyle(Qt::DashLine);

		if(!tag)
			bodies[obj_idx]->setBrush(this->getFillStyle(atribs[obj_idx]));
		else
		{
			pen.setColor(tag->getElementColor(tag_attribs[obj_idx], ColorId::BorderColor));
			bodies[obj_idx]->setBrush(tag->getFillStyle(tag_attribs[obj_idx]));
		}

		bodies[obj_idx]->setPen(pen);

		if(obj_idx==0)
			bodies[obj_idx]->setPos(title->pos().x(), title->boundingRect().height()-1);
		else
		{
			if(bodies[0]->isVisible())
				bodies[obj_idx]->setPos(title->pos().x(),
										title->boundingRect().height() +
										bodies[0]->boundingRect().height() - 2);
			else
				bodies[obj_idx]->setPos(title->pos().x(), title->boundingRect().height()-1);
		}

		groups[obj_idx]->setPos(bodies[obj_idx]->pos());

		subitems=groups[obj_idx]->childItems();
		while(!subitems.isEmpty())
		{
			col_item=dynamic_cast<TableObjectView *>(subitems.front());
			subitems.pop_front();
			col_item->setChildObjectXPos(TableObjectView::ConstrAliasLabel,
																	 width - col_item->getChildObject(TableObjectView::ConstrAliasLabel)->boundingRect().width() - (2 * HorizSpacing) - 1);
			const auto numbers = mdm_table && obj_idx == 0 ? constraintNumbers({static_cast<Column *>(col_item->getUnderlyingObject())}) :
								 std::vector<std::pair<Constraint *, int>>{};
			const auto badge_right = width - 2 * badge_gap;
			const auto badge_width = numbers.empty() ? 0 : numbers.size() * (badge_size + badge_gap) - badge_gap;
			col_item->alignInlineCatalogIcons(numbers.empty() ? width - 5 * HorizSpacing : badge_right - badge_width - 2 * HorizSpacing);
			if(!numbers.empty())
			{
				const auto y = col_item->mapToItem(this, col_item->boundingRect().center()).y();
				const auto *name = static_cast<QGraphicsSimpleTextItem *>(col_item->getChildObject(TableObjectView::NameLabel));
				double left = badge_right - badge_width;
				for(const auto &[constraint, number] : numbers)
				{
					markers.push_back({constraint, number, QRectF(left, y - badge_size / 2, badge_size, badge_size), {},
										   name->brush().color(), {}, {}, {}});
					left += badge_size + badge_gap;
				}
			}

			//Generating the connection points of the columns
			if(obj_idx==0)
			{
				tab_obj=dynamic_cast<TableObject *>(col_item->getUnderlyingObject());
				cy=title->boundingRect().height() + col_item->pos().y() + (col_item->boundingRect().height()/2);
				conn_points[tab_obj].resize(2);
				conn_points[tab_obj][BaseTableView::LeftConnPoint]=QPointF(col_item->pos().x() - 1.5, cy);
				conn_points[tab_obj][BaseTableView::RightConnPoint]=QPointF(col_item->pos().x() + width - 1.5  , cy);
			}
		}
	}

	const double line_height = std::max(constraint_metrics.height(), badge_size) + 2 * VertSpacing;
	const double panel_height = line_height * diagram_constraints.size();
	const double footer_height = show_footer ? std::max({line_height, name_metrics.height() + 2 * VertSpacing,
															 18.0 * getFontFactor() * getScreenDpiFactor()}) : 0;
	const double native_footer_height = !mdm_table && show_status ? attribs_toggler->boundingRect().height() : 0;
	const bool height_retained = BaseTableView::__configureObject(width, panel_height, footer_height + native_footer_height,
																 retain_size ? old_height : 0);
	if(width_retained || height_retained)
	{
		auto layout = table->getDiagramLayout();
		layout.table_size = bounding_rect.size();
		table->setDiagramLayout(layout);
	}
	last_layout_size = table->getDiagramLayout().table_size;
	mdm_footer->status = migration_status;
	mdm_footer->setVisible(show_footer);
	constraint_panel->setVisible(panel_height > 0);
	if(show_footer)
	{
		const double footer_y = bounding_rect.height() - footer_height;
		mdm_footer->setRect(QRectF(0, 0, width, footer_height));
		mdm_footer->setPos(0, footer_y);
		if(native_footer_height > 0)
			attribs_toggler->setY(footer_y - native_footer_height);
		mdm_footer->setBrush(attribs_toggler->brush());
		mdm_footer->setPen(attribs_toggler->pen());
		mdm_footer->mnemonic = mnemonic;
		mdm_footer->external_label = external_label;
		const double status_height = name_metrics.height() + VertSpacing;
		const double status_x = width - 2 * badge_gap - footer_icons_width - status_width;
		mdm_footer->status_bounds = show_status ?
			QRectF(status_x, (footer_height - status_height) / 2, status_width, status_height) : QRectF();
		mdm_footer->translation_present = translated;
		const QRectF right_control(width - 2 * badge_gap - icon_size, (footer_height - icon_size) / 2, icon_size, icon_size);
		mdm_footer->translation = show_translation ? right_control : QRectF();
		mdm_footer->root_visibility = show_root_visibility ? right_control : QRectF();
		mdm_footer->catalog = show_catalog ? right_control.translated(show_translation ? -icon_size - 2 * badge_gap : 0, 0) : QRectF();
		mdm_footer->update();
		if(panel_height > 0)
		{
			const double panel_y = footer_y - panel_height;
			constraint_panel->setRect(QRectF(0, 0, width, panel_height));
			constraint_panel->setPos(0, panel_y);
			constraint_panel->setBrush(body->brush());
			// The footer already draws the bottom edge of this section.
			QPainterPath border(QPointF(0, panel_height));
			border.lineTo(0, 0);
			border.lineTo(width, 0);
			border.lineTo(width, panel_height);
			constraint_border->setPen(body->pen());
			constraint_border->setPath(border);
			for(size_t index = 0; index < diagram_constraints.size(); ++index)
			{
				const auto &entry = diagram_constraints[index];
				const double y = panel_y + index * line_height;
				const QRectF row(1, y, width - 2, line_height);
				constraint_rows.append(new ConstraintRowView(entry.constraint, constraint_panel, row.translated(0, -panel_y)));
				markers.push_back({entry.constraint, static_cast<int>(index + 1),
								   QRectF(2 * badge_gap, y + (line_height - badge_size) / 2, badge_size, badge_size),
								   row, {}, entry.name, entry.kind, Mdm::constraintPresetLabel(entry.preset)});
			}
		}
	}
	constraint_markers->setMarkers(std::move(markers));

	if(table->isPartitioned())
		table_tooltip += UtilsNs::formatMessage(QString("\n%1 %2 (%3)")
																						.arg(UtilsNs::DataSeparator,
																									tr("Partitioned"), ~table->getPartitioningType()));

	if(table->isPartition())
	{
		table_tooltip += UtilsNs::formatMessage(QString("\n%1 %2 of `%3'")
																						.arg(UtilsNs::DataSeparator, tr("Partition"),
																									table->getPartitionedTable()->getSignature(true)));
		pen = attribs_toggler->pen();
		pen.setStyle(Qt::DashLine);
		attribs_toggler->setPen(pen);
	}

	BaseObjectView::__configureObject();
	configureTag();
	if(external && sql_disabled_item)
		sql_disabled_item->hide();
	else
		configureSQLDisabledInfo();

	if(!BaseTable::isGeomChangesIgnored())
	{
		if((old_width!=0 && this->bounding_rect.width()!=old_width) ||
			 (old_height!=0 && this->bounding_rect.height()!=old_height))
			emit s_objectDimensionChanged();
		else
			requestRelationshipsUpdate();
	}
}

QPointF TableView::getConnectionPoints(TableObject *tab_obj, ConnectionPoint conn_pnt)
{
	if(!tab_obj)
		throw Exception(ErrorCode::OprNotAllocatedObject,PGM_FUNC,PGM_FILE,PGM_LINE);

	if(conn_pnt > RightConnPoint)
		throw Exception(ErrorCode::RefElementInvalidIndex,PGM_FUNC,PGM_FILE,PGM_LINE);

	const auto entry = conn_points.find(tab_obj);
	if(entry == conn_points.end())
		return QPointF(conn_pnt == LeftConnPoint ? bounding_rect.left() : bounding_rect.right(), bounding_rect.center().y());

	return entry->second[conn_pnt];
}
