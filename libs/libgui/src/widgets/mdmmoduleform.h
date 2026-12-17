/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDMMODULEFORM_H
#define MDMMODULEFORM_H

#include "mdm.h"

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
