/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDMCONSTRAINTS_H
#define MDMCONSTRAINTS_H

#include "coreglobal.h"
#include <QSet>
#include <QString>
#include <vector>

class Column;
class Constraint;
class PgSqlType;
class Table;

namespace Mdm
{

enum class ConstraintPreset { Custom, OptionalOne, RequiredOne, AllOrNone, AtLeastOne, ValidPeriod, NoOverlap };

struct DiagramConstraint
{
	Constraint *constraint;
	QSet<Column *> columns;
	QString name, kind;
	ConstraintPreset preset;
};

__libcore bool isDiagramConstraint(Constraint *constraint);
__libcore std::vector<DiagramConstraint> diagramConstraints(Table *table);
__libcore QString constraintPresetLabel(ConstraintPreset preset);
__libcore QString constraintRangeConstructor(PgSqlType type);

}

#endif
