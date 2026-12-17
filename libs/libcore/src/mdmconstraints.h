/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDMCONSTRAINTS_H
#define MDMCONSTRAINTS_H

#include "coreglobal.h"
#include <QSet>
#include <QString>
#include <optional>
#include <vector>

class Column;
class Constraint;
class PgSqlType;
class Table;

namespace Mdm
{

enum class ConstraintPreset { Custom, OptionalOne, RequiredOne, AllOrNone, AtLeastOne, ValidPeriod, NoOverlap,
	Nonblank, SingleLine, Email, WebUrl, HttpsUrl, Iban, Phone, Positive, Nonnegative, NumericRange };

struct DiagramConstraint
{
	Constraint *constraint;
	QSet<Column *> columns;
	QString name, kind;
	ConstraintPreset preset;
};

struct StandardDomain
{
	QString name, type, check, expression;
};

__libcore const std::vector<StandardDomain> &standardDomains();
__libcore bool isStandardDomain(const QString &schema, const QString &name);
__libcore bool isDiagramConstraint(Constraint *constraint);
__libcore std::vector<DiagramConstraint> diagramConstraints(Table *table);
__libcore QString constraintPresetLabel(ConstraintPreset preset);
__libcore QSet<Column *> checkColumns(Table *table, const QString &expression, bool *parsed = nullptr);
__libcore std::optional<QString> rebindCheckColumn(Table *table, const QString &expression, Column *column, const QString &name);
__libcore bool isTextCheckType(PgSqlType type);
__libcore std::vector<ConstraintPreset> fieldCheckPresets(PgSqlType type);
__libcore std::vector<ConstraintPreset> standardCheckPresets(const std::vector<Column *> &columns);
__libcore bool isStandardMultiColumnCheck(Table *table, const QString &expression);
__libcore QString fieldCheckLabel(ConstraintPreset preset);
__libcore QString fieldCheckExpression(ConstraintPreset preset, const QString &value,
									   const QString &lower = {}, const QString &upper = {});
__libcore QString constraintRangeConstructor(PgSqlType type);
__libcore Constraint *standardDictionaryUnique(Table *table, const QString &column_name);
__libcore QString effectivityConstraintName(Table *table);
__libcore Constraint *standardEffectivityConstraint(Table *table);

}

#endif
