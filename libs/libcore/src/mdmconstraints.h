/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDMCONSTRAINTS_H
#define MDMCONSTRAINTS_H

#include "coreglobal.h"
#include <QSet>
#include <vector>

class Column;
class Constraint;
class Table;

namespace Mdm
{

struct DiagramConstraint
{
	Constraint *constraint;
	QSet<Column *> columns;
};

__libcore bool isDiagramConstraint(Constraint *constraint);
__libcore std::vector<DiagramConstraint> diagramConstraints(Table *table);

}

#endif
