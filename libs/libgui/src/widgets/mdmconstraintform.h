/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDM_CONSTRAINT_FORM_H
#define MDM_CONSTRAINT_FORM_H

#include "constraint.h"
#include <memory>
#include <optional>
#include "mdmconstraints.h"

class DatabaseModel;
class Extension;
class OperationList;
class Table;
class QWidget;

namespace Mdm
{
struct ConstraintSelection
{
	Table *table = nullptr;
	std::vector<Column *> columns;
};

struct ConstraintDraft
{
	QString name, expression;
	std::vector<Column *> columns;
	std::vector<ExcludeElement> elements;
	bool advanced = false;
	bool gist = false;
	bool needs_btree_gist = false;
};

ConstraintSelection constraintSelection(const std::vector<BaseObject *> &objects);
std::optional<ConstraintDraft> configureConstraint(QWidget *parent, DatabaseModel *model,
												 const ConstraintSelection &selection, ConstraintType type);
QString checkPresetExpression(ConstraintPreset preset, const std::vector<Column *> &columns,
							  const QString &minimum = {}, const QString &maximum = {});
std::unique_ptr<Extension> newNoOverlapExtension(DatabaseModel *model, Table *table);
ConstraintDraft noOverlapDraft(DatabaseModel *model, const QString &name, const std::vector<Column *> &keys,
								 Column *lower, Column *upper, bool inclusive_end = false);
void addConstraint(DatabaseModel *model, OperationList *operations, Table *table,
				   ConstraintType type, ConstraintDraft &draft);
}

#endif
