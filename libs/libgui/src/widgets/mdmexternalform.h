/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDMEXTERNALFORM_H
#define MDMEXTERNALFORM_H

#include "guiglobal.h"
#include "mdmstandardcolumns.h"
#include <optional>

class ModelWidget;

namespace Mdm
{
struct ExternalIdentity
{
	QString path, name, mnemonic;
	TableKind kind = TableKind::Business;

	QString tableName() const;
	QString keyName() const;
	QString error() const;
};

bool externalTableForm(ModelWidget *parent, DatabaseModel *model, OperationList *operations,
					   BaseObject *initial_schema, const QPointF &position, int scene_index, Table *table = nullptr);
__libgui QString applyExternalEdit(DatabaseModel *model, OperationList *operations, Table *table,
						  const ExternalIdentity &identity, const QString &description, const QString &key_description,
						  const std::optional<QString> &source_file = std::nullopt);
}

#endif
