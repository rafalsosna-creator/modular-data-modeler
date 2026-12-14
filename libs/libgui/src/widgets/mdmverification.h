/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDMVERIFICATION_H
#define MDMVERIFICATION_H

#include <QStringList>

class DatabaseModel;

namespace Mdm
{
struct Verification
{
	int repairs = 0;
	QStringList problems;
};

Verification verify(DatabaseModel *model);
}

#endif
