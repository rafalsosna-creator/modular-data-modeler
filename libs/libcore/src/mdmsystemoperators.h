/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDM_SYSTEM_OPERATORS_H
#define MDM_SYSTEM_OPERATORS_H

#include "pgsqltypes/pgsqltype.h"

class DatabaseModel;
class Operator;

namespace Mdm
{
void ensureSystemOperators(DatabaseModel *model);
QString referencedSystemOperatorXml(DatabaseModel *model);
__libcore Operator *systemOperator(DatabaseModel *model, const QString &name, PgSqlType left, PgSqlType right);
}

#endif
