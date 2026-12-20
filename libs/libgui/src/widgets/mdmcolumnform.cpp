/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#include "mdmcolumnform.h"
#include "databasemodel.h"
#include "mdmstandardcolumns.h"
#include "mdmconstraints.h"
#include "mdmverification.h"
#include <QScopeGuard>
#include "operationlist.h"
#include "dbobjects/pgsqltypewidget.h"
#include "relationshipview.h"
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QIntValidator>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QTabWidget>
#include <algorithm>
#include <memory>

namespace
{

constexpr int MaxVarcharLength = 10 * 1024 * 1024;
constexpr int MaxNumericPrecision = 1000;

const QStringList StandardColumnTypes {"smallint", "integer", "bigint", "numeric", "boolean", "text",
									   "varchar", "date", "time", "timestamptz", "uuid", "inet", "bytea"};

QString tr(const char *text)
{
	return QCoreApplication::translate("MdmColumnForm", text);
}

QString validateColumnType(PgSqlType type)
{
	const auto name = type.getTypeName(false);
	if((name == "varchar" || name == "character varying") && type.getLength() > MaxVarcharLength)
		return tr("%1 must be an integer from %2 to %3.").arg(tr("Length")).arg(1).arg(MaxVarcharLength);
	if((name == "numeric" || name == "decimal") && type.getLength() > MaxNumericPrecision)
		return tr("%1 must be an integer from %2 to %3.").arg(tr("Precision")).arg(1).arg(MaxNumericPrecision);
	return {};
}

bool validColumnName(const QString &name)
{
	static const QRegularExpression convention(QStringLiteral("^[a-z][A-Za-z0-9]*$"));
	return convention.match(name).hasMatch();
}

void rollbackColumnEdit(OperationList *operations, int initial)
{
	operations->ignoreOperationChain(true);
	while(operations->getCurrentIndex() > initial)
	{
		operations->undoOperation();
		operations->removeLastOperation();
	}
	operations->ignoreOperationChain(false);
}

class FieldChecksEditor : public QWidget
{
	using Preset = Mdm::ConstraintPreset;
	QFormLayout *layout;
	QList<QPair<Preset, QCheckBox *>> options;
	QHash<Preset, QString> check_names;
	QLineEdit minimum, maximum;

	QString checkName(Preset preset, const QString &old_name, const QString &new_name) const
	{
		const auto existing = check_names.value(preset);
		if(existing.startsWith(old_name + '_'))
			return new_name + existing.mid(old_name.size());
		return existing.isEmpty() ? new_name + '_' + Mdm::fieldCheckLabel(preset) + "_sc" : existing;
	}

	QString expression(Preset preset, const QString &name) const
	{
		return Mdm::fieldCheckExpression(preset, BaseObject::formatName(name), minimum.text(), maximum.text());
	}

public:
	explicit FieldChecksEditor(QWidget *parent, Column *column = nullptr) : QWidget(parent)
	{
		layout = new QFormLayout(this);
		auto *table = column ? static_cast<Table *>(column->getParentTable()) : nullptr;
		for(auto preset : {Preset::Nonblank, Preset::SingleLine, Preset::Email, Preset::WebUrl, Preset::HttpsUrl,
						   Preset::Iban, Preset::Phone, Preset::Positive, Preset::Nonnegative, Preset::NumericRange})
		{
			auto *checkbox = new QCheckBox(Mdm::constraintPresetLabel(preset), this);
			checkbox->setObjectName("mdm_field_check_" + Mdm::fieldCheckLabel(preset));
			options.append({preset, checkbox});
			layout->addRow(checkbox);
			if(!table)
				continue;
			const auto name = checkName(preset, {}, column->getName());
			auto *constraint = table->getConstraint(name);
			if(constraint && constraint->getConstraintType() != ConstraintType::Check)
				constraint = nullptr;
			if(!constraint)
				for(auto *object : *table->getObjectList(ObjectType::Constraint))
				{
					auto *candidate = static_cast<Constraint *>(object);
					if(preset != Preset::NumericRange && candidate->getConstraintType() == ConstraintType::Check &&
					   candidate->getName().endsWith("_sc") &&
					   candidate->getExpression() == expression(preset, column->getName()))
					{
						constraint = candidate;
						break;
					}
				}
			if(constraint)
			{
				check_names.insert(preset, constraint->getName());
				checkbox->setChecked(true);
				if(preset == Preset::NumericRange)
				{
					const auto bounds = QRegularExpression(R"( BETWEEN ([+\-0-9.]+) AND ([+\-0-9.]+)$)")
						.match(constraint->getExpression());
					minimum.setText(bounds.captured(1));
					maximum.setText(bounds.captured(2));
				}
			}
		}
		layout->addRow(::tr("Minimum"), &minimum);
		layout->addRow(::tr("Maximum"), &maximum);
		QObject::connect(options.back().second, &QCheckBox::toggled, this, [this](bool selected) {
			layout->setRowVisible(&minimum, selected && !options.back().second->isHidden());
			layout->setRowVisible(&maximum, selected && !options.back().second->isHidden());
		});
	}

	void setType(PgSqlType type)
	{
		const auto available = Mdm::fieldCheckPresets(type);
		for(const auto &[preset, checkbox] : options)
			layout->setRowVisible(checkbox, std::find(available.begin(), available.end(), preset) != available.end());
		layout->setRowVisible(&minimum, options.back().second->isChecked() && !options.back().second->isHidden());
		layout->setRowVisible(&maximum, options.back().second->isChecked() && !options.back().second->isHidden());
	}

	QString validate(Table *table, const QString &old_name, const QString &new_name)
	{
		for(const auto &[preset, checkbox] : options)
		{
			if(!checkbox->isChecked() || checkbox->isHidden())
				continue;
			const auto name = checkName(preset, old_name, new_name);
			if(name.toUtf8().size() > BaseObject::ObjectNameMaxLength ||
			   (name != check_names.value(preset) && table->getConstraint(name)))
				return ::tr("The generated CHECK name is unavailable.");
			if(preset == Preset::NumericRange)
			{
				static const QRegularExpression decimal(R"(^[+-]?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)$)");
				if(!decimal.match(minimum.text()).hasMatch() || !decimal.match(maximum.text()).hasMatch() ||
				   minimum.text().toDouble() > maximum.text().toDouble())
					return ::tr("Enter a valid minimum and maximum.");
			}
		}
		return {};
	}

	bool apply(Table *table, OperationList *operations, const QString &old_name, const QString &new_name)
	{
		bool changed = false;
		for(const auto &[preset, checkbox] : options)
		{
			auto *existing = check_names.contains(preset) ? table->getConstraint(check_names.value(preset)) : nullptr;
			const bool selected = checkbox->isChecked() && !checkbox->isHidden();
			if(existing && !selected)
			{
				operations->registerObject(existing, Operation::ObjRemoved, table->getObjectIndex(existing), table);
				table->removeObject(existing);
				changed = true;
			}
			else if(selected)
			{
				const auto name = checkName(preset, old_name, new_name);
				const auto sql = expression(preset, new_name);
				if(existing && (existing->getName() != name || existing->getExpression() != sql))
				{
					operations->registerObject(existing, Operation::ObjModified, -1, table);
					existing->setName(name);
					existing->setExpression(sql);
					changed = true;
				}
				else if(!existing)
				{
					auto check = std::make_unique<Constraint>();
					check->setName(name);
					check->setConstraintType(ConstraintType::Check);
					check->setExpression(sql);
					table->addConstraint(check.get());
					operations->registerObject(check.release(), Operation::ObjCreated, -1, table);
					changed = true;
				}
			}
		}
		return changed;
	}
};

bool fixedColumnDefinition(Table *table, const QString &name)
{
	const auto kind = Mdm::standardColumnKind(table);
	return (kind == Mdm::TableKind::Dictionary && (name == "name" || name == "description" ||
												 name == "ordinal" || name == "activeFlag")) ||
			(kind == Mdm::TableKind::Enum && (name == "label" || name == "description" || name == "code")) ||
			(kind == Mdm::TableKind::Translation && name == "languageCode") ||
			Mdm::isAuditColumn(name);
}

Column *mainColumn(Column *column)
{
	auto *table = static_cast<Table *>(column->getParentTable());
	if(auto *source = Mdm::translatedMainColumn(table, column->getName()))
		return source;
	return column;
}

struct ColumnDefinition
{
	QString name;
	PgSqlType type;
	bool mandatory;
	std::optional<QString> description = {};
	std::optional<QString> default_value = {};
};

QString applyColumnDefinition(DatabaseModel *model, OperationList *operations, Column *column, ColumnDefinition definition)
{
	auto *table = static_cast<Table *>(column->getParentTable());
	const bool rename = definition.name != column->getName();
	const bool change_type = !definition.type.isExactTo(column->getType());
	if(fixedColumnDefinition(table, column->getName()))
		return tr("The modeling standard defines this column.");
	const auto kind = Mdm::standardColumnKind(table);
	if((rename || change_type) && !Mdm::effectivityColumnType(kind, column->getName()).isEmpty())
		return tr("The modeling standard defines the name and type of this column.");
	if(rename)
	{
		if(!validColumnName(definition.name) || definition.name.size() > BaseObject::ObjectNameMaxLength)
			return tr("Use camelCase without underscores for the column name.");
		if(fixedColumnDefinition(table, definition.name) || !Mdm::effectivityColumnType(kind, definition.name).isEmpty())
			return tr("This name is reserved for a standard column.");
	}

	std::vector<Column *> affected {column};
	if(Mdm::isTranslatableColumn(table, column))
	{
		for(auto *object : *model->getObjectList(ObjectType::Table))
		{
			auto *extension = static_cast<Table *>(object);
			if(Mdm::translationOwner(extension) == table)
			{
				if(auto *copy = extension->getColumn(column->getName()); copy && (rename || change_type || copy->isNotNull()))
					affected.push_back(copy);
			}
		}
	}
	if(affected.size() > 1 && change_type && !Mdm::isTextCheckType(definition.type))
		return tr("Remove the language columns before changing this field to a non-text type.");

	for(auto *field : affected)
	{
		auto *owner = static_cast<Table *>(field->getParentTable());
		if(model->isProtected() || owner->isProtected() || owner->getSchema()->isProtected() ||
				field->isProtected() || field->isAddedByRelationship())
			return tr("This column or one of its translations is protected.");
		const bool primary_key = owner->isConstraintRefColumn(field, ConstraintType::PrimaryKey);
		if(!(field == column && definition.mandatory) && (field->isIdentity() || primary_key))
			return tr("A primary key or identity column cannot be optional.");
		if((rename || change_type) && (primary_key || owner->isConstraintRefColumn(field, ConstraintType::ForeignKey)))
			return tr("Edit the key or relationship to change this column's name or type.");
		if(rename && owner->getColumn(definition.name))
			return tr("A column with this name already exists in %1.").arg(owner->getSignature());
		if(change_type)
		{
			for(auto *reference : field->getReferences())
			{
				auto *key = dynamic_cast<Constraint *>(reference);
				if(key && key->getConstraintType() == ConstraintType::ForeignKey)
					return tr("This column is referenced by a foreign key.");
			}
		}
	}

	QHash<Constraint *, QString> check_changes;
	if(rename)
		for(auto *field : affected)
		{
			auto *owner = static_cast<Table *>(field->getParentTable());
			for(auto *object : *owner->getObjectList(ObjectType::Constraint))
			{
				auto *check = static_cast<Constraint *>(object);
				if(check->getConstraintType() != ConstraintType::Check ||
				   !Mdm::checkColumns(owner, check->getExpression()).contains(field))
					continue;
				if(check->isProtected())
					return tr("A CHECK that uses this column is protected.");
				const auto rebound = Mdm::rebindCheckColumn(owner, check->getExpression(), field, definition.name);
				if(!rebound)
					return tr("A CHECK that uses this column could not be updated.");
				check_changes.insert(check, *rebound);
			}
		}

	const bool own_chain = (affected.size() > 1 || !check_changes.isEmpty()) && !operations->isOperationChainStarted();
	const int initial_operation = operations->getCurrentIndex();
	if(own_chain)
		operations->startOperationChain(true);
	try
	{
		for(auto it = check_changes.cbegin(); it != check_changes.cend(); ++it)
		{
			auto *check = it.key();
			operations->registerObject(check, Operation::ObjModified, -1, check->getParentTable());
			check->setExpression(it.value());
		}
		for(auto *field : affected)
		{
			auto *owner = static_cast<Table *>(field->getParentTable());
			operations->registerObject(field, Operation::ObjModified, -1, owner);
			if(field == column && definition.description)
				field->setDiagramDescription(*definition.description);
			if(field == column && definition.default_value)
				field->setDefaultValue(*definition.default_value);
			if(rename)
				field->setName(definition.name);
			if(change_type)
				field->setType(definition.type);
			const bool mandatory = field == column && definition.mandatory;
			if(field->isNotNull() != mandatory)
				field->setNotNull(mandatory);
			owner->resetHashCode();
			owner->setModified(true);
			model->updateViewsReferencingTable(owner);

			std::vector<Constraint *> keys;
			owner->getForeignKeys(keys, true);
			for(auto *key : keys)
			{
				if(!key->isColumnExists(field, Constraint::SourceCols))
					continue;
				if(auto *relationship = model->getRelationship(owner, key->getReferencedTable(), key))
				{
					const auto columns = key->getColumns(Constraint::SourceCols);
					relationship->setMandatoryTable(BaseRelationship::DstTable,
						std::any_of(columns.cbegin(), columns.cend(), [](Column *col) { return col->isNotNull(); }));
					if(auto *view = dynamic_cast<RelationshipView *>(relationship->getOverlyingObject()))
						view->invalidateRoute();
				}
			}
		}
		if(own_chain)
			operations->finishOperationChain();
	}
	catch(Exception &error)
	{
		rollbackColumnEdit(operations, initial_operation);
		if(own_chain)
			operations->finishOperationChain();
		return error.getErrorMessage();
	}
	return {};
}

}

bool Mdm::canAddColumn(Table *table)
{
	return describe(table).has_value() && !isNamespace(table) && !isExternal(table) && !table->isProtected();
}

bool Mdm::canEditColumn(Column *column)
{
	auto *table = column ? dynamic_cast<Table *>(column->getParentTable()) : nullptr;
	if(!table || Mdm::isExternal(table) || table->isProtected() || column->isProtected() || column->isAddedByRelationship())
		return false;
	auto *source = mainColumn(column);
	auto *owner = static_cast<Table *>(source->getParentTable());
	return !owner->isProtected() && !source->isProtected() && !source->isAddedByRelationship() &&
			!fixedColumnDefinition(owner, source->getName());
}

QString Mdm::prepareNewColumn(DatabaseModel *model, Table *table, NewColumn &definition)
{
	if(!canAddColumn(table) || model->isProtected())
		return tr("The module is protected or unavailable.");

	definition.name = definition.name.trimmed();
	if(!validColumnName(definition.name) || definition.name.size() > BaseObject::ObjectNameMaxLength)
		return tr("Use camelCase without underscores for the column name.");
	if(table->getColumn(definition.name))
		return tr("A column with this name already exists.");

	const auto kind = standardColumnKind(table);
	if(isRequiredDictionaryColumn(kind, definition.name))
	{
		definition.mandatory = true;
		if(definition.name == "ordinal")
		{
			if(!definition.default_value.isEmpty())
				return tr("The modeling standard defines this column.");
			auto *key = table->getPrimaryKey();
			if(!key || key->getColumnCount(Constraint::SourceCols) != 1)
				return tr("The dictionary needs a single-column primary key.");
			definition.type = key->getColumn(0, Constraint::SourceCols)->getType().getAliasType();
		}
		else
			definition.type = PgSqlType("boolean");
	}

	const auto effectivity_type = effectivityColumnType(kind, definition.name);
	if(!effectivity_type.isEmpty())
	{
		QStringList names {definition.name};
		for(const auto &name : effectivityColumns())
			if(table->getColumn(name))
				names << name;
		if(invalidEffectivityBounds(names))
			return tr("Choose a single effectivity bound or one supported Date or Dati pair.");
		definition.type = PgSqlType(effectivity_type);
	}

	return validateColumnType(definition.type);
}

QString Mdm::addColumn(DatabaseModel *model, OperationList *operations, Table *table, NewColumn definition)
{
	if(const auto failure = prepareNewColumn(model, table, definition); !failure.isEmpty())
		return failure;

	auto column = std::make_unique<Column>();
	try
	{
		const auto kind = standardColumnKind(table);
		if(const auto type = effectivityColumnType(kind, definition.name);
		   !type.isEmpty())
		{
			const std::vector<OptionalColumnChange> changes {
				{{{definition.name}, type, nullptr, nullptr, true}, true, definition.mandatory}
			};
			const bool own_chain = !operations->isOperationChainStarted();
			if(own_chain)
				operations->startOperationChain();
			const auto finish = qScopeGuard([&]() { if(own_chain) operations->finishOperationChain(); });
			const auto failure = updateOptionalColumns(model, operations, table, *kind, changes);
			if(!failure.isEmpty())
				return failure;
			auto *added = table->getColumn(definition.name);
			added->setDiagramDescription(definition.description);
			if(!definition.default_value.isEmpty())
				added->setDefaultValue(definition.default_value);
		}
		else if(kind == TableKind::Dictionary && definition.name == "ordinal")
		{
			const std::vector<OptionalColumnChange> changes {{{{"ordinal"}, {}, &ColumnOptions::ordinal}, true}};
			const bool own_chain = !operations->isOperationChainStarted();
			if(own_chain)
				operations->startOperationChain();
			const auto finish = qScopeGuard([&]() { if(own_chain) operations->finishOperationChain(); });
			const auto failure = updateOptionalColumns(model, operations, table, *kind, changes);
			if(!failure.isEmpty())
				return failure;
			table->getColumn(definition.name)->setDiagramDescription(definition.description);
		}
		else
		{
			column->setName(definition.name);
			column->setDiagramDescription(definition.description);
			column->setType(definition.type);
			column->setNotNull(definition.mandatory);
			if(!definition.default_value.isEmpty())
				column->setDefaultValue(definition.default_value);
			table->addColumn(column.get());
			operations->registerObject(column.get(), Operation::ObjCreated, -1, table);
			column.release();
		}
		table->setModified(true);
		return {};
	}
	catch(Exception &failure)
	{
		if(column && column->getParentTable() == table && table->getColumn(definition.name) == column.get())
			table->removeObject(column.get());
		return failure.getErrorMessage();
	}
}

Mdm::ColumnDialogResult Mdm::createColumn(QWidget *parent, DatabaseModel *model, OperationList *operations, Table *table)
{
	QDialog form(parent);
	form.setObjectName(QStringLiteral("mdm_column_form"));
	form.setWindowTitle(tr("New column"));
	QVBoxLayout dialog_layout(&form);
	QTabWidget tabs;
	QWidget fields;
	QFormLayout layout(&fields);
	FieldChecksEditor checks(&tabs);
	tabs.addTab(&fields, tr("Column"));
	tabs.addTab(&checks, tr("Standard checks"));
	dialog_layout.addWidget(&tabs);
	QLineEdit name;
	QPlainTextEdit description;
	description.setObjectName(QStringLiteral("mdm_column_description"));
	description.setMaximumHeight(64);
	name.setObjectName(QStringLiteral("mdm_column_name"));
	name.setMaxLength(BaseObject::ObjectNameMaxLength);
	QCheckBox optional(tr("Optional"));
	optional.setChecked(true);
	optional.setObjectName(QStringLiteral("mdm_column_optional"));
	QComboBox type;
	type.setObjectName(QStringLiteral("mdm_column_type"));
	type.addItems(StandardColumnTypes);
	for(auto *domain : *model->getObjectList(ObjectType::Domain))
		type.addItem(domain->getSignature());
	type.setCurrentText(QStringLiteral("varchar"));
	QLineEdit length, precision, scale;
	length.setObjectName(QStringLiteral("mdm_column_length"));
	length.setValidator(new QIntValidator(1, MaxVarcharLength, &length));
	precision.setObjectName(QStringLiteral("mdm_column_precision"));
	precision.setValidator(new QIntValidator(1, MaxNumericPrecision, &precision));
	scale.setObjectName(QStringLiteral("mdm_column_scale"));
	scale.setValidator(new QIntValidator(0, MaxNumericPrecision, &scale));
	const auto kind = standardColumnKind(table);
	QObject::connect(&name, &QLineEdit::textChanged, &form, [&](const QString &text) {
		const auto column_name = text.trimmed();
		const bool required = isRequiredDictionaryColumn(kind, column_name);
		const bool active_flag = required && column_name == "activeFlag";
		const bool ordinal = required && column_name == "ordinal";
		const auto effectivity_type = effectivityColumnType(kind, column_name);
		if(required)
			optional.setChecked(false);
		if(active_flag)
			type.setCurrentText(QStringLiteral("boolean"));
		else if(ordinal)
			type.setCurrentText(table->getPrimaryKey()->getColumn(0, Constraint::SourceCols)->getType().getAliasType().getTypeName(false));
		else if(!effectivity_type.isEmpty())
			type.setCurrentText(effectivity_type);
		optional.setEnabled(!required);
		type.setEnabled(!active_flag && !ordinal && effectivity_type.isEmpty());
	});
	QLabel error;
	error.setTextFormat(Qt::PlainText);
	error.setWordWrap(true);
	const auto length_label = tr("Length");
	const auto precision_label = tr("Precision");
	const auto scale_label = tr("Scale");
	layout.addRow(tr("Name"), &name);
	layout.addRow(tr("Data type"), &type);
	layout.addRow(length_label, &length);
	layout.addRow(precision_label, &precision);
	layout.addRow(scale_label, &scale);
	layout.addRow(&optional);
	layout.addRow(tr("Description"), &description);
	layout.addRow(&error);
	const auto show_type_parameters = [&]() {
		const bool numeric = type.currentText() == "numeric";
		layout.setRowVisible(&length, type.currentText() == "varchar");
		layout.setRowVisible(&precision, numeric);
		layout.setRowVisible(&scale, numeric);
		checks.setType(PgSqlType::parseString(type.currentText()));
	};
	QObject::connect(&type, &QComboBox::currentTextChanged, &form, show_type_parameters);
	show_type_parameters();
	QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
	auto *advanced = buttons.addButton(tr("Advanced"), QDialogButtonBox::ActionRole);
	dialog_layout.addWidget(&buttons);
	ColumnDialogResult result = ColumnDialogResult::Cancelled;
	QObject::connect(&buttons, &QDialogButtonBox::rejected, &form, &QDialog::reject);
	QObject::connect(advanced, &QPushButton::clicked, &form, [&]() {
		result = ColumnDialogResult::Advanced;
		form.accept();
	});
	const auto valid_parameter = [&](QLineEdit &field, const QString &label) {
		if(field.text().isEmpty() || field.hasAcceptableInput())
			return true;
		auto *validator = static_cast<const QIntValidator *>(field.validator());
		error.setText(tr("%1 must be an integer from %2 to %3.").arg(label).arg(validator->bottom()).arg(validator->top()));
		field.setFocus();
		return false;
	};
	QObject::connect(&buttons, &QDialogButtonBox::accepted, &form, [&]() {
		const auto column_name = name.text().trimmed();
		if(!canAddColumn(table) || model->isProtected())
		{
			error.setText(tr("The module is protected or unavailable."));
			return;
		}
		if(!validColumnName(column_name))
		{
			error.setText(tr("Use camelCase without underscores for the column name."));
			return;
		}
		if(table->getColumn(column_name))
		{
			error.setText(tr("A column with this name already exists."));
			return;
		}
		if(const auto failure = checks.validate(table, {}, column_name); !failure.isEmpty())
		{
			error.setText(failure);
			tabs.setCurrentIndex(0);
			return;
		}
		const bool required = isRequiredDictionaryColumn(kind, column_name);
		const auto effectivity_type = effectivityColumnType(kind, column_name);
		if(!effectivity_type.isEmpty())
		{
			QStringList names {column_name};
			for(const auto &name : effectivityColumns())
				if(table->getColumn(name))
					names << name;
			if(invalidEffectivityBounds(names))
			{
				error.setText(tr("Choose a single effectivity bound or one supported Date or Dati pair."));
				return;
			}
		}
		const auto type_name = required && column_name == "activeFlag" ? QStringLiteral("boolean") :
								effectivity_type.isEmpty() ? type.currentText() : effectivity_type;
		if(type_name == "varchar" && !valid_parameter(length, length_label))
			return;
		const int precision_value = precision.validator()->locale().toInt(precision.text());
		const int scale_value = scale.validator()->locale().toInt(scale.text());
		if(type_name == "numeric")
		{
			if(!valid_parameter(precision, precision_label) || !valid_parameter(scale, scale_label))
				return;
			if(precision.text().isEmpty() && !scale.text().isEmpty())
			{
				error.setText(tr("Enter a precision to set the scale."));
				precision.setFocus();
				return;
			}
			if(scale_value > precision_value)
			{
				error.setText(tr("Scale cannot exceed precision."));
				scale.setFocus();
				return;
			}
		}
		const bool own_chain = !operations->isOperationChainStarted();
		const int initial_operation = operations->getCurrentIndex();
		if(own_chain)
			operations->startOperationChain(true);
		const auto finish = qScopeGuard([&] { if(own_chain) operations->finishOperationChain(); });
		try
		{
			auto column_type = PgSqlType::parseString(type_name);
			if(type_name == "varchar")
				column_type.setLength(length.validator()->locale().toInt(length.text()));
			else if(type_name == "numeric" && precision_value > 0)
			{
				column_type.setLength(precision_value);
				column_type.setPrecision(scale_value);
			}
			const auto failure = addColumn(model, operations, table,
										   {column_name, column_type, !optional.isChecked(), description.toPlainText(), {}});
			if(!failure.isEmpty())
			{
				error.setText(failure);
				return;
			}
			checks.apply(table, operations, {}, column_name);
			result = ColumnDialogResult::Created;
			form.accept();
		}
		catch(Exception &failure)
		{
			rollbackColumnEdit(operations, initial_operation);
			error.setText(failure.getErrorMessage());
		}
	});
	name.setFocus();
	form.exec();
	return result;
}

void Mdm::removeColumn(DatabaseModel *model, OperationList *operations, Column *column)
{
	auto *table = column->getParentTable();
	if(model->isProtected() || table->isProtected() || table->getSchema()->isProtected() ||
	   column->isSystemObject() || column->isProtected() || column->isAddedByRelationship() ||
	   isAuditColumn(column->getName()))
		throw Exception(Exception::getErrorMessage(ErrorCode::RemProtectedObject)
							.arg(column->getName(true), column->getTypeName()),
						ErrorCode::RemProtectedObject, PGM_FUNC, PGM_FILE, PGM_LINE);

	const bool start_chain = !operations->isOperationChainStarted();
	if(start_chain)
		operations->startOperationChain(true);
	const auto finish = qScopeGuard([&] { if(start_chain) operations->finishOperationChain(); });
	const auto before = operations->getCurrentIndex();
	try
	{
		removeStandardConstraintForColumn(operations, column);
		operations->registerObject(column, Operation::ObjRemoved, table->getObjectIndex(column), table);
		try
		{
			table->removeObject(column);
		}
		catch(...)
		{
			operations->ignoreOperationChain(true);
			operations->removeLastOperation();
			operations->ignoreOperationChain(false);
			throw;
		}
		model->removePermissions(column);
		table->setModified(true);
		static_cast<Schema *>(table->getSchema())->setModified(true);
		auto *module = dynamic_cast<Table *>(table);
		if(module)
		{
			if(!effectivityColumnType(standardColumnKind(module), column->getName()).isEmpty())
				syncEffectivityConstraint(model, operations, module, true);
			model->validateRelationships(column, module);
		}
		model->updateViewsReferencingTable(module);
	}
	catch(...)
	{
		// If validation rejects the column, restore any already-removed standard constraint.
		operations->ignoreOperationChain(true);
		const auto restore = qScopeGuard([&] { operations->ignoreOperationChain(false); });
		while(operations->getCurrentIndex() > before)
		{
			operations->undoOperation();
			operations->removeLastOperation();
		}
		throw;
	}
}

QString Mdm::updateColumn(DatabaseModel *model, OperationList *operations, Column *column,
						  const ColumnUpdate &update, bool &changed)
{
	changed = false;
	if(!canEditColumn(column) || model->isProtected())
		return tr("The column is protected or defined by the modeling standard.");
	auto *source = mainColumn(column);
	auto *owner = static_cast<Table *>(source->getParentTable());
	if(owner->getSchema()->isProtected())
		return tr("The column belongs to a protected schema.");

	ColumnDefinition definition {update.name.value_or(source->getName()).trimmed(),
		update.type.value_or(source->getType()), update.mandatory.value_or(source->isNotNull()),
		update.description, update.default_value};
	if(update.type)
		if(const auto failure = validateColumnType(definition.type); !failure.isEmpty())
			return failure;
	const bool change_description = definition.description && *definition.description != source->getDiagramDescription();
	const bool change_default = definition.default_value && definition.default_value->trimmed() != source->getDefaultValue();
	if(definition.default_value && (source->isIdentity() || source->getSequence() || source->isGenerated()))
		return tr("Edit the identity, sequence or generated definition to change this column's default.");
	if(definition.name == source->getName() && definition.type.isExactTo(source->getType()) &&
	   definition.mandatory == source->isNotNull())
	{
		if(!change_description && !change_default)
			return {};
		operations->registerObject(source, Operation::ObjModified, -1, owner);
		if(change_description)
			source->setDiagramDescription(*definition.description);
		if(change_default)
		{
			source->setDefaultValue(*definition.default_value);
			owner->resetHashCode();
			owner->setModified(true);
		}
		changed = true;
		return {};
	}

	const auto result = applyColumnDefinition(model, operations, source, definition);
	changed = result.isEmpty();
	return result;
}

QString Mdm::setColumnMandatory(DatabaseModel *model, OperationList *operations, Column *column, bool mandatory)
{
	bool changed = false;
	ColumnUpdate update;
	update.mandatory = mandatory;
	return updateColumn(model, operations, column, update, changed);
}

bool Mdm::editColumn(QWidget *parent, DatabaseModel *model, OperationList *operations, Column *column, ColumnField field)
{
	auto *source = mainColumn(column);
	QDialog form(parent);
	QVBoxLayout dialog_layout(&form);
	QTabWidget tabs;
	QWidget fields;
	QFormLayout layout(&fields);
	FieldChecksEditor checks(&tabs, source);
	tabs.addTab(&fields, tr("Column"));
	tabs.addTab(&checks, tr("Standard checks"));
	dialog_layout.addWidget(&tabs);
	form.setObjectName(QStringLiteral("mdm_edit_column_form"));
	form.setWindowTitle(tr("Edit column"));
	QLineEdit name(source->getName());
	QPlainTextEdit description(source->getDiagramDescription());
	description.setObjectName(QStringLiteral("mdm_column_description"));
	description.setMaximumHeight(64);
	name.setMaxLength(BaseObject::ObjectNameMaxLength);
	name.setObjectName(QStringLiteral("mdm_edit_column_name"));
	PgSQLTypeWidget type;
	auto &type_choices = *type.type_cmb;
	type_choices.setObjectName(QStringLiteral("mdm_edit_column_type"));
	auto original_type = source->getType();
	type.setAttributes(original_type, model, true, UserTypeConfig::AllUserTypes, true, false);
	auto base_type = original_type.getTypeName(false);
	if(base_type == "timestamp with time zone")
		base_type = QStringLiteral("timestamptz");
	else if(base_type == "character varying")
		base_type = QStringLiteral("varchar");
	auto type_names = StandardColumnTypes;
	for(auto *domain : *model->getObjectList(ObjectType::Domain))
		type_names.append(domain->getSignature());
	const int original_index = original_type.getDimension() == 0 ?
								type_names.indexOf(original_type.isUserType() ? original_type.getObject()->getSignature() : base_type) : -1;
	{
		const QSignalBlocker blocking(&type_choices);
		type_choices.setEditable(false);
		type_choices.clear();
		type_choices.addItems(type_names);
		type_choices.setPlaceholderText(tr("Current type (%1)").arg(original_type.getTypeSql()));
		type_choices.setCurrentIndex(-1);
	}
	type_choices.setCurrentIndex(original_index);
	const auto initial_type = original_index < 0 ? original_type : type.getPgSQLType();
	checks.setType(original_type);
	QObject::connect(&type_choices, &QComboBox::currentTextChanged, &form, [&](const QString &selected) {
		checks.setType(selected.isEmpty() ? original_type : PgSqlType::parseString(selected));
	});
	QCheckBox optional(tr("Optional"));
	optional.setObjectName(QStringLiteral("mdm_edit_column_optional"));
	optional.setChecked(!source->isNotNull());
	const bool fixed_effectivity = !effectivityColumnType(standardColumnKind(static_cast<Table *>(source->getParentTable())),
													 source->getName()).isEmpty();
	name.setReadOnly(fixed_effectivity);
	type.setEnabled(!fixed_effectivity);
	layout.addRow(tr("Name"), &name);
	layout.addRow(&type);
	layout.addRow(&optional);
	layout.addRow(tr("Description"), &description);
	if(fixed_effectivity)
		optional.setFocus();
	else if(field == ColumnField::Name)
	{
		name.setFocus();
		name.selectAll();
	}
	else
		type_choices.setFocus();
	QLabel error;
	error.setTextFormat(Qt::PlainText);
	error.setWordWrap(true);
	layout.addRow(&error);
	QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
	dialog_layout.addWidget(&buttons);
	bool changed = false;
	QObject::connect(&buttons, &QDialogButtonBox::rejected, &form, &QDialog::reject);
	QObject::connect(&buttons, &QDialogButtonBox::accepted, &form, [&]() {
		const auto new_name = name.text().trimmed();
		auto new_type = original_type;
		if(type_choices.currentIndex() >= 0)
		{
			try
			{
				auto selected_type = type.getPgSQLType();
				if(type_choices.currentIndex() != original_index || !selected_type.isExactTo(initial_type))
					new_type = selected_type;
			}
			catch(Exception &failure)
			{
				error.setText(failure.getErrorMessage());
				return;
			}
		}
		const bool mandatory = !optional.isChecked();
		auto *table = static_cast<Table *>(source->getParentTable());
		const auto old_name = source->getName();
		if(const auto failure = checks.validate(table, old_name, new_name); !failure.isEmpty())
		{
			error.setText(failure);
			tabs.setCurrentIndex(0);
			return;
		}
		const bool own_chain = !operations->isOperationChainStarted();
		const int initial_operation = operations->getCurrentIndex();
		if(own_chain)
			operations->startOperationChain(true);
		const auto finish = qScopeGuard([&] { if(own_chain) operations->finishOperationChain(); });
		const ColumnUpdate update {new_name, new_type, mandatory, description.toPlainText(), {}};
		const auto message = updateColumn(model, operations, source, update, changed);
		if(!message.isEmpty())
		{
			error.setText(message);
			return;
		}
		try
		{
			changed = checks.apply(table, operations, old_name, new_name) || changed;
		}
		catch(Exception &failure)
		{
			rollbackColumnEdit(operations, initial_operation);
			changed = false;
			error.setText(failure.getErrorMessage());
			return;
		}
		if(changed)
			table->setModified(true);
		form.accept();
	});
	form.exec();
	return changed;
}
