/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDMMODULEFORM_H
#define MDMMODULEFORM_H

#include "mdmstandardcolumns.h"
#include <QSizeF>

class OperationList;
class QWidget;

namespace Mdm
{

struct DragOrigin
{
	Table *table;
	Kind kind;
	bool outside_path = false;
};

struct ModuleCreation
{
	TableKind kind = TableKind::Business;
	QString name, mnemonic, path, description, role;
	ColumnOptions fields{};
	std::optional<DragOrigin> origin;
	bool mandatory = false;
	bool selected_root = false;
	bool no_overlap = false;
	QSizeF diagram_size;
};

Table *createModule(DatabaseModel *model, OperationList *operations, BaseObject *schema,
					const QPointF &position, int scene_index, const ModuleCreation &definition);

void createLanguageExtension(DatabaseModel *model, OperationList *operations, Table *owner,
							 const QStringList &columns, const QPointF &position, int scene_index,
							 const QString &description = {});
bool updateLanguageExtension(DatabaseModel *model, OperationList *operations, Table *owner,
							 const QStringList &columns, const std::optional<QString> &description = {});

bool createModule(QWidget *parent, DatabaseModel *model, OperationList *operations,
				  BaseObject *initial_schema, const QPointF &position, int scene_index,
				  std::optional<DragOrigin> origin = {}, Table *translation_target = nullptr);

}

#endif
