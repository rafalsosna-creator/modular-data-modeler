/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDM_H
#define MDM_H

#include "table.h"
#include <optional>

class BaseRelationship;
class DatabaseModel;

namespace Mdm
{

enum class Kind { Membership, Ownership, Descriptive, Reference };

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
__libcore bool isNamespace(Table *table);
__libcore bool isDictionary(Table *table);
__libcore Table *findModule(DatabaseModel *model, BaseObject *schema, const QString &mnemonic,
							 bool *ambiguous = nullptr);
__libcore Table *physicalTarget(DatabaseModel *model, Table *table);
__libcore QString foreignKeyColumn(const QString &key, Kind kind, const QString &role);
__libcore void recordLinkIntent(Column *column, bool outside_path, const QString &namespace_target);
__libcore std::optional<Link> describeLink(BaseRelationship *relationship);

}

#endif
