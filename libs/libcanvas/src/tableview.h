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

/**
\ingroup libcanvas
\class TableView
\brief Implements the graphical representation for tables.
*/

#ifndef TABLE_VIEW_H
#define TABLE_VIEW_H

#include "physicaltable.h"
#include "basetableview.h"
#include "mdmconstraints.h"

class MdmConstraintMarkers;
class MdmModuleFooter;
#include "tabletitleview.h"
#include "tableobjectview.h"
#include <QPointer>
#include <QHash>

class __libcanvas TableView: public BaseTableView {
	Q_OBJECT

	public:
		struct InlineCatalog
		{
			QPointer<TableView> catalog;
			QPointer<BaseRelationship> relationship;
			QString column, label;
			bool mandatory, enumeration, translated;

			bool operator==(const InlineCatalog &other) const;
		};

		struct CatalogControl
		{
			TableView *catalog = nullptr;
			BaseRelationship *relationship = nullptr;
			bool translation = false;
		};

	private:
		std::map<TableObject *, std::vector<QPointF>> conn_points;
		std::vector<InlineCatalog> inline_catalogs;
		QPointer<TableView> catalog_owner, catalog_parent;
		bool catalog_hidden = false;
		bool translation_present = false;
		MdmModuleFooter *mdm_footer;
		RoundedRectItem *constraint_panel;
		QGraphicsPathItem *constraint_border;
		QList<TableObjectView *> constraint_rows;
		MdmConstraintMarkers *constraint_markers;
		std::vector<Mdm::DiagramConstraint> diagram_constraints;
		QHash<unsigned, bool> column_drafts;
		QSizeF last_layout_size;
		bool footerCatalogControlAt(const QPointF &scene_position) const;
		QVariant itemChange(GraphicsItemChange change, const QVariant &value) override;
		void hoverMoveEvent(QGraphicsSceneHoverEvent *event) override;

	public:
		TableView(PhysicalTable *table);
		QPointF getConnectionPoints(TableObject *tab_obj, ConnectionPoint conn_pnt);
		Qt::Edges resizeEdgesAt(const QPointF &scene_position, double tolerance);
		TableObjectView *columnRowAt(const QPointF &scene_position) const;
		TableObjectView *selectableRowAt(const QPointF &scene_position) const;
		bool catalogIconAt(const QPointF &scene_position) const;
		CatalogControl catalogControlAt(const QPointF &scene_position);
		bool translationControlAt(const QPointF &scene_position) const;
		bool migrationStatusControlAt(const QPointF &scene_position) const;
		bool moduleNameAt(const QPointF &scene_position) const;
		bool moduleMnemonicAt(const QPointF &scene_position) const;
		bool rootVisibilityControlAt(const QPointF &scene_position) const;
		void refreshRootVisibility();
		std::vector<std::pair<Constraint *, int>> constraintNumbers(const std::vector<Column *> &columns) const;
		int diagramConstraintCount() const { return static_cast<int>(diagram_constraints.size()); }
		bool isCatalogFoldable() const { return catalog_owner; }
		TableView *catalogOwner() const { return catalog_owner; }
		TableView *catalogParent() const { return catalog_parent; }
		void setCatalogPresentation(TableView *owner, TableView *parent, std::vector<InlineCatalog> rows, bool show_on_canvas);

	private slots:
		void configureObject() override;

	signals:
		void s_constraintNumbersChanged();
};

#endif
