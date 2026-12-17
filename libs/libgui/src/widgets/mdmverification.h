/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDMVERIFICATION_H
#define MDMVERIFICATION_H

#include "guiglobal.h"
#include <QStringList>

class DatabaseModel;
class OperationList;
class Table;

namespace Mdm
{
struct Verification
{
	QStringList repairs;
	QStringList problems;
};

__libgui Verification verify(DatabaseModel *model, Table *only = nullptr, OperationList *operations = nullptr);
}

#endif
