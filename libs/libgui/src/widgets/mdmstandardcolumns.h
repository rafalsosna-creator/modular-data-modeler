/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDMSTANDARDCOLUMNS_H
#define MDMSTANDARDCOLUMNS_H

#include "mdm.h"
#include <QStringList>
#include <memory>

class OperationList;

namespace Mdm
{

enum class TableKind { Business, Dictionary, Enum, Register, Translation, Namespace };

struct ColumnOptions
{
	bool description;
	bool ordinal;
	bool active_flag;
	bool code;
	bool changes;
	QStringList effectivity;
	QStringList required_effectivity;
};

struct OptionalColumnGroup
{
	QStringList names;
	QString type;
	bool ColumnOptions::*enabled = nullptr;
	Column *translated_from = nullptr;
	bool effectivity = false;
};

struct OptionalColumnChange
{
	OptionalColumnGroup group;
	bool enabled;
	std::optional<bool> not_null = {};
};

std::optional<TableKind> standardColumnKind(Table *table);
bool isRequiredDictionaryColumn(std::optional<TableKind> kind, const QString &name);
bool hasCustomAuditColumns(Table *table);
QString effectivityColumnType(std::optional<TableKind> kind, const QString &name);
std::vector<OptionalColumnGroup> optionalColumnGroups(TableKind kind, Table *translation_owner = nullptr);
QString updateOptionalColumns(DatabaseModel *model, OperationList *operations, Table *table, TableKind kind,
							 const std::vector<OptionalColumnChange> &changes, bool validate_only = false);

QString tableSuffix(TableKind kind);
QString primaryKeyType(TableKind kind);
bool relationNameExists(DatabaseModel *model, BaseObject *schema, const QString &name);
std::unique_ptr<Table> makeDefaultRoot(DatabaseModel *model, BaseObject *schema, const QString &name, const QString &mnemonic);
std::unique_ptr<Table> makeRootMirror(DatabaseModel *model, BaseObject *schema, Table *root);
std::unique_ptr<Index> makeForeignKeyIndex(const QString &name, Column *column);
bool isTranslatableColumn(Table *owner, Column *column);
void addStandardColumns(DatabaseModel *model, Table *table, TableKind kind, const QString &mnemonic,
						const ColumnOptions &options, Table *translation_owner, const QStringList &translated_columns);

}

#endif
