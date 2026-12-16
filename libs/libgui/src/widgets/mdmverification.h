/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDMVERIFICATION_H
#define MDMVERIFICATION_H

#include <QStringList>

class DatabaseModel;
class Table;

namespace Mdm
{
struct Verification
{
	QStringList repairs;
	QStringList problems;
};

Verification verify(DatabaseModel *model, Table *only = nullptr);
}

#endif
