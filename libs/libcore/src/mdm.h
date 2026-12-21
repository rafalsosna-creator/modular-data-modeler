/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDM_H
#define MDM_H

#include "table.h"
#include <memory>
#include <optional>

class BaseRelationship;
class DatabaseModel;

namespace Mdm
{

enum class Kind { Membership, Ownership, Descriptive, Reference };
enum class ModelFileRole { Current, Changes };

__libcore bool hasModelFileRole(const QString &filename, ModelFileRole role);

struct Module
{
	QString path;
	QString mnemonic;
	Column *key;

	QString fullMnemonic() const { return path + mnemonic; }
};

struct Link
{
	Kind kind;
	QString role;
	bool mandatory;
	bool in_path;
	Table *graphical_target;
};

__libcore std::optional<Module> describe(Table *table);
__libcore QString moduleName(const QString &physical_name, const QString &path);
__libcore Table *findModuleByName(DatabaseModel *model, BaseObject *schema, const QString &path, const QString &name);
__libcore bool isExternal(const BaseObject *object);
__libcore bool isNamespace(Table *table);
__libcore bool isRootModule(Table *table);
__libcore std::vector<Table *> rootModules(DatabaseModel *model);
__libcore bool isRootHidden(Table *table);
__libcore void setRootHidden(Table *table, bool hidden);
__libcore bool isDefaultRoot(Table *table);
__libcore void markDefaultRoot(Table *table);
__libcore std::vector<Table *> defaultRoots(DatabaseModel *model, const BaseObject *schema = nullptr);
__libcore Table *defaultRoot(DatabaseModel *model, const BaseObject *schema = nullptr, const QString &mnemonic = {});
__libcore QString lastRootMnemonic(const DatabaseModel *model);
__libcore void setLastRootMnemonic(DatabaseModel *model, const QString &mnemonic);
__libcore bool isDictionary(Table *table);
__libcore bool isLanguageExtension(Table *table);
__libcore const QStringList &catalogColumns(Table *table);
__libcore bool isAuditColumn(const QString &name);
__libcore bool isAuditForeignKey(Constraint *key);
__libcore const QStringList &effectivityColumns();
__libcore bool hasOnlyCatalogColumns(Table *table);
__libcore bool applyColumnOrder(Table *table, const QStringList &names, bool keep_audit_slots = false);
__libcore bool putPrimaryKeyFirst(Table *table, Column *key);
__libcore QString translationTableName(const QString &owner_name);
__libcore Table *translationOwner(Table *table);
__libcore bool canTranslate(Table *table);
__libcore Table *languageExtensionOf(Table *table);
__libcore QString translationForeignKeyName(const QString &owner_mnemonic, const QString &column_name);
__libcore Table *findModule(DatabaseModel *model, BaseObject *schema, const QString &mnemonic,
							 bool *ambiguous = nullptr);
__libcore Table *physicalTarget(DatabaseModel *model, Table *table);
__libcore QString foreignKeyColumn(const QString &key, Kind kind, const QString &role);
__libcore QString foreignKeyConstraintName(const QString &source_mnemonic, const QString &column_name);
__libcore QString foreignKeyIndexName(const QString &constraint_name);
__libcore std::unique_ptr<Index> makeForeignKeyIndex(const QString &name, Column *column);
__libcore bool relationNameExists(DatabaseModel *model, BaseObject *schema, const QString &name);
__libcore void addTranslationOwnerKey(DatabaseModel *model, Table *extension, Table *owner, Column *column);
__libcore bool isForeignKeyIndex(Index *index, Column *column);
__libcore Index *foreignKeyIndex(Table *owner, Constraint *foreign_key);
__libcore void recordLinkIntent(Column *column, bool outside_path, const QString &namespace_target);
__libcore std::optional<Link> describeLink(BaseRelationship *relationship);
__libcore std::optional<Link> describeForeignKey(Constraint *foreign_key);

}

#endif
