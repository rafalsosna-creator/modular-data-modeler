/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDMEXTERNALFORM_H
#define MDMEXTERNALFORM_H

#include "guiglobal.h"
#include "mdmstandardcolumns.h"
#include <optional>

class ModelWidget;
class Schema;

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

std::optional<ExternalIdentity> editableExternalIdentity(Table *table);
std::unique_ptr<DatabaseModel> loadExternalSource(const QString &file, QString &absolute_file);
QString createExternalTable(DatabaseModel *model, OperationList *operations, Schema *schema,
						   const ExternalIdentity &identity, const QString &description, const QString &key_description,
						   const QPointF &position, int scene_index);
QString importExternalTable(DatabaseModel *model, OperationList *operations, Schema *schema, Table *source,
						   const QString &source_file, const QPointF &position, int scene_index);

bool externalTableForm(ModelWidget *parent, DatabaseModel *model, OperationList *operations,
					   BaseObject *initial_schema, const QPointF &position, int scene_index, Table *table = nullptr);
__libgui QString applyExternalEdit(DatabaseModel *model, OperationList *operations, Table *table,
						  const ExternalIdentity &identity, const QString &description, const QString &key_description,
						  const std::optional<QString> &source_file = std::nullopt,
						  const std::optional<QString> &source_table = std::nullopt);
}

#endif
