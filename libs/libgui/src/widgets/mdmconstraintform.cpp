/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#include "mdmconstraintform.h"
#include "databasemodel.h"
#include "mdm.h"
#include "mdmconstraints.h"
#include "mdmstandardcolumns.h"
#include "mdmsystemoperators.h"
#include "operationlist.h"
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QSignalBlocker>
#include <algorithm>
#include <memory>

namespace
{
QString tr(const char *text)
{
	return QCoreApplication::translate("MdmConstraintForm", text);
}

using Preset = Mdm::ConstraintPreset;

using Period = std::pair<Column *, Column *>;

Period periodInOrder(Column *first, Column *second)
{
	return first->getName().startsWith("expiry") && second->getName().startsWith("effective") ?
			Period{second, first} : Period{first, second};
}

bool isRangeColumn(PgSqlType type)
{
	return !type.getDimension() && (type.isRangeType() || type == "datemultirange");
}

Operator *equalityOperator(DatabaseModel *model, Column *column)
{
	auto type = column->getType();
	if(isRangeColumn(type))
		type = PgSqlType(type.getTypeName(false).endsWith("multirange") ? "anymultirange" : "anyrange");
	return Mdm::systemOperator(model, "=", type, type);
}

QString expressionFor(Preset preset, const QStringList &names, const Period &period)
{
	if(preset == Preset::Custom)
		return names.join(", ");
	if(preset == Preset::ValidPeriod)
		return period.second->getName(true) + " >= " + period.first->getName(true);
	if(names.size() == 1 && !Mdm::fieldCheckLabel(preset).isEmpty())
		return Mdm::fieldCheckExpression(preset, names.front());
	const auto count = QStringLiteral("num_nonnulls(%1)").arg(names.join(", "));
	switch(preset)
	{
		case Preset::OptionalOne: return count + " <= 1";
		case Preset::RequiredOne: return count + " = 1";
		case Preset::AllOrNone: return count + QStringLiteral(" IN (0, %1)").arg(names.size());
		case Preset::AtLeastOne: return count + " >= 1";
		default: return {};
	}
}
}

Mdm::ConstraintSelection Mdm::constraintSelection(const std::vector<BaseObject *> &objects)
{
	ConstraintSelection selection;
	for(auto *object : objects)
	{
		std::vector<Column *> columns;
		if(auto *column = dynamic_cast<Column *>(object))
			columns.push_back(column);
		else if(auto *relationship = dynamic_cast<BaseRelationship *>(object))
		{
			if(auto *fk = relationship->getReferenceForeignKey())
				columns = fk->getColumns(Constraint::SourceCols);
		}
		if(columns.empty())
			return {};
		for(auto *column : columns)
		{
			auto *table = dynamic_cast<Table *>(column->getParentTable());
			if(!table || (selection.table && selection.table != table))
				return {};
			selection.table = table;
			if(std::find(selection.columns.begin(), selection.columns.end(), column) == selection.columns.end())
				selection.columns.push_back(column);
		}
	}
	if(!describe(selection.table) || isNamespace(selection.table) || isLanguageExtension(selection.table))
		return {};
	return selection;
}

std::optional<Mdm::ConstraintDraft> Mdm::configureConstraint(QWidget *parent, DatabaseModel *model,
													   const ConstraintSelection &selection, ConstraintType type)
{
	const auto module = describe(selection.table);
	if(!module || selection.columns.empty())
		return {};
	const auto suffix = type == ConstraintType::Unique ? "_u" : type == ConstraintType::Check ? "_c" : "_e";
	QDialog form(parent);
	form.setObjectName("mdm_constraint_form");
	form.setWindowTitle(type == ConstraintType::Unique ? tr("New UNIQUE constraint") :
						type == ConstraintType::Check ? tr("New CHECK constraint") : tr("New EXCLUDE constraint"));
	QFormLayout layout(&form);
	QLineEdit name;
	name.setObjectName("mdm_constraint_name");
	if(type == ConstraintType::Unique && selection.columns.size() == 1)
		name.setText(selection.columns.front()->getName());
	QLabel preview;
	preview.setObjectName("mdm_constraint_name_preview");
	preview.setTextFormat(Qt::PlainText);
	preview.setTextInteractionFlags(Qt::TextSelectableByMouse);
	layout.addRow(tr("Name"), &name);
	layout.addRow(tr("Generated name"), &preview);

	QListWidget ordered;
	ordered.setObjectName("mdm_constraint_columns");
	QComboBox preset, period_choice;
	QLineEdit minimum, maximum;
	minimum.setObjectName("mdm_check_minimum");
	maximum.setObjectName("mdm_check_maximum");
	preset.setObjectName("mdm_constraint_preset");
	period_choice.setObjectName("mdm_constraint_period");
	std::vector<Period> periods;
	QStringList names;
	for(auto *column : selection.columns)
		names << column->getName(true);
	if(type == ConstraintType::Unique)
	{
		ordered.addItems(names);
		ordered.setDragDropMode(QAbstractItemView::InternalMove);
		ordered.setDefaultDropAction(Qt::MoveAction);
		layout.addRow(tr("Columns (drag to reorder)"), &ordered);
	}
	else
	{
		const auto add = [&](Preset item) { preset.addItem(constraintPresetLabel(item), static_cast<int>(item)); };
		preset.addItem(tr("Custom"), static_cast<int>(Preset::Custom));
		if(type == ConstraintType::Check)
		{
			for(const auto item : standardCheckPresets(selection.columns))
			{
				add(item);
				if(item == Preset::ValidPeriod)
					periods.push_back(periodInOrder(selection.columns[0], selection.columns[1]));
			}
		}
		else
		{
			for(auto first = selection.columns.begin(); first != selection.columns.end(); ++first)
			{
				const auto range = constraintRangeConstructor((*first)->getType());
				if(range.isEmpty())
					continue;
				for(auto second = first + 1; second != selection.columns.end(); ++second)
				{
					if(!(*first)->getType().isEquivalentTo((*second)->getType()) || range != constraintRangeConstructor((*second)->getType()))
						continue;
					if(std::all_of(selection.columns.cbegin(), selection.columns.cend(), [&](Column *column) {
						return column == *first || column == *second || equalityOperator(model, column);
					}))
					{
						const auto pair = periodInOrder(*first, *second);
						periods.push_back(pair);
						period_choice.addItem(QStringLiteral("%1 → %2").arg(pair.first->getName(), pair.second->getName()));
					}
				}
			}
			if(!periods.empty() && systemOperator(model, "&&", PgSqlType("anyrange"), PgSqlType("anyrange")))
				add(Preset::NoOverlap);
		}
		layout.addRow(tr("Preset"), &preset);
		if(type == ConstraintType::Check)
		{
			layout.addRow(tr("Minimum"), &minimum);
			layout.addRow(tr("Maximum"), &maximum);
		}
		if(type == ConstraintType::Exclude && periods.size() > 1)
		{
			layout.addRow(tr("Period bounds"), &period_choice);
			layout.setRowVisible(&period_choice, false);
			QObject::connect(&preset, &QComboBox::currentIndexChanged, &form, [&]() {
				layout.setRowVisible(&period_choice, static_cast<Preset>(preset.currentData().toInt()) == Preset::NoOverlap);
			});
		}
	}

	QLabel error;
	error.setWordWrap(true);
	layout.addRow(&error);
	QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
	layout.addRow(&buttons);
	QString custom_name = name.text();
	const auto update_name = [&]() {
		const auto chosen = static_cast<Preset>(preset.currentData().toInt());
		const bool check = type == ConstraintType::Check;
		const bool standard = check && chosen != Preset::Custom;
		const bool one_column = selection.columns.size() == 1;
		const bool fixed_name = standard && one_column;
		const auto label = fixed_name ? fieldCheckLabel(chosen) : custom_name.trimmed();
		{
			const QSignalBlocker blocker(&name);
			name.setText(fixed_name ? label : custom_name);
			name.setEnabled(!fixed_name);
		}
		const bool range = check && chosen == Preset::NumericRange;
		if(check)
		{
			layout.setRowVisible(&minimum, range);
			layout.setRowVisible(&maximum, range);
		}
		const auto prefix = check ? (one_column ? selection.columns.front()->getName() + "_" : QString())
								  : module->fullMnemonic() + '_';
		const auto generated = prefix + label + (standard ? "_sc" : suffix);
		preview.setText(generated);
		static const QRegularExpression camel_case("^[a-z][A-Za-z0-9]*$");
		QString message;
		if(!(check && one_column && !standard && label.isEmpty()) && !camel_case.match(label).hasMatch())
			message = tr("Enter a camelCase name without underscores.");
		else if(generated.toUtf8().size() > BaseObject::ObjectNameMaxLength)
			message = tr("The generated name exceeds PostgreSQL's identifier length limit.");
		else if(selection.table->getConstraint(generated) || (type != ConstraintType::Check &&
				 relationNameExists(model, selection.table->getSchema(), generated)))
			message = tr("The generated name is already in use.");
		else if(range)
		{
			static const QRegularExpression decimal(R"(^[+-]?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)$)");
			if(!decimal.match(minimum.text()).hasMatch() || !decimal.match(maximum.text()).hasMatch() ||
				minimum.text().toDouble() > maximum.text().toDouble())
				message = tr("Enter a valid minimum and maximum.");
		}
		error.setText(message);
		buttons.button(QDialogButtonBox::Ok)->setEnabled(message.isEmpty());
	};
	QObject::connect(&name, &QLineEdit::textChanged, &form, [&](const QString &text) {
		if(name.isEnabled())
			custom_name = text;
		update_name();
	});
	QObject::connect(&preset, &QComboBox::currentIndexChanged, &form, update_name);
	QObject::connect(&minimum, &QLineEdit::textChanged, &form, update_name);
	QObject::connect(&maximum, &QLineEdit::textChanged, &form, update_name);
	QObject::connect(&buttons, &QDialogButtonBox::rejected, &form, &QDialog::reject);
	QObject::connect(&buttons, &QDialogButtonBox::accepted, &form, &QDialog::accept);
	update_name();
	name.setFocus();
	if(form.exec() != QDialog::Accepted)
		return {};

	ConstraintDraft draft;
	draft.name = preview.text();
	const auto chosen = static_cast<Preset>(preset.currentData().toInt());
	draft.advanced = type != ConstraintType::Unique && chosen == Preset::Custom;
	if(type == ConstraintType::Unique)
		for(int idx = 0; idx < ordered.count(); ++idx)
			draft.columns.push_back(selection.columns.at(names.indexOf(ordered.item(idx)->text())));
	else if(type == ConstraintType::Check)
		draft.expression = checkPresetExpression(chosen, selection.columns, minimum.text(), maximum.text());
	else
	{
		if(chosen == Preset::NoOverlap)
		{
			const auto [lower, upper] = periods.at(period_choice.currentIndex());
			std::vector<Column *> keys;
			for(auto *column : selection.columns)
				if(column != lower && column != upper)
					keys.push_back(column);
			return noOverlapDraft(model, draft.name, keys, lower, upper);
		}
		for(auto *column : selection.columns)
		{
			ExcludeElement element;
			element.setColumn(column);
			element.setSortingEnabled(false);
			element.setOperator(equalityOperator(model, column));
			draft.elements.push_back(element);
		}
	}
	return draft;
}

QString Mdm::checkPresetExpression(ConstraintPreset preset, const std::vector<Column *> &columns,
								   const QString &minimum, const QString &maximum)
{
	QStringList names;
	for(auto *column : columns)
		names << column->getName(true);
	if(preset == Preset::NumericRange)
		return fieldCheckExpression(preset, names.front(), minimum, maximum);
	const auto period = preset == Preset::ValidPeriod ? periodInOrder(columns.at(0), columns.at(1)) : Period{};
	return expressionFor(preset, names, period);
}

Mdm::ConstraintDraft Mdm::noOverlapDraft(DatabaseModel *model, const QString &name, const std::vector<Column *> &keys,
										 Column *lower, Column *upper, bool inclusive_end)
{
	ConstraintDraft draft;
	draft.name = name;
	draft.gist = true;
	for(auto *column : keys)
	{
		ExcludeElement element;
		element.setColumn(column);
		element.setSortingEnabled(false);
		element.setOperator(equalityOperator(model, column));
		draft.elements.push_back(element);
		draft.needs_btree_gist |= !isRangeColumn(column->getType());
	}
	ExcludeElement range;
	range.setExpression(QStringLiteral("%1(%2, %3, '%4')").arg(constraintRangeConstructor(lower->getType()),
								lower->getName(true), upper->getName(true), inclusive_end ? QStringLiteral("[]") : QStringLiteral("[)")));
	range.setSortingEnabled(false);
	range.setOperator(systemOperator(model, "&&", PgSqlType("anyrange"), PgSqlType("anyrange")));
	draft.elements.push_back(range);
	return draft;
}

std::unique_ptr<Extension> Mdm::newNoOverlapExtension(DatabaseModel *model, Table *table)
{
	if(model->getExtension("btree_gist"))
		return {};
	auto gist = std::make_unique<Extension>();
	gist->setName("btree_gist");
	auto *schema = model->getSchema("public");
	gist->setSchema(schema ? schema : table->getSchema());
	return gist;
}

void Mdm::addConstraint(DatabaseModel *model, OperationList *operations, Table *table, ConstraintType type, ConstraintDraft &draft)
{
	auto constraint = std::make_unique<Constraint>();
	constraint->setName(draft.name);
	constraint->setConstraintType(type);
	constraint->addColumns(draft.columns, Constraint::SourceCols);
	constraint->setExpression(draft.expression);
	constraint->addExcludeElements(draft.elements);
	if(draft.gist)
		constraint->setIndexType(IndexingType(IndexingType::Gist));

	auto gist = draft.needs_btree_gist ? newNoOverlapExtension(model, table) : nullptr;
	try
	{
		if(gist)
			model->addExtension(gist.get());
		table->addConstraint(constraint.get());
	}
	catch(...)
	{
		if(table->getConstraint(draft.name) == constraint.get())
			table->removeObject(constraint.get());
		if(gist && model->getExtension("btree_gist") == gist.get())
			model->removeExtension(gist.get());
		throw;
	}
	// MAM repairs made while opening a model have no undo list.
	if(!operations)
	{
		gist.release();
		constraint.release();
		return;
	}

	const bool start_chain = gist && !operations->isOperationChainStarted();
	if(start_chain)
		operations->startOperationChain();
	const auto finish = qScopeGuard([&]() { if(start_chain) operations->finishOperationChain(); });
	if(gist)
		operations->registerObject(gist.release(), Operation::ObjCreated);
	operations->registerObject(constraint.release(), Operation::ObjCreated, -1, table);
	table->setModified(true);
}
