/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#include "mdmcolumnform.h"
#include "databasemodel.h"
#include "mdmstandardcolumns.h"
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
#include <algorithm>
#include <memory>

namespace
{

const QStringList StandardColumnTypes {"smallint", "integer", "bigint", "numeric", "boolean", "text",
									   "varchar", "date", "time", "timestamptz", "uuid", "bytea"};

QString tr(const char *text)
{
	return QCoreApplication::translate("MdmColumnForm", text);
}

bool validColumnName(const QString &name)
{
	static const QRegularExpression convention(QStringLiteral("^[a-z][A-Za-z0-9]*$"));
	return convention.match(name).hasMatch();
}

bool fixedColumnDefinition(Table *table, const QString &name)
{
	const auto kind = Mdm::standardColumnKind(table);
	return (kind == Mdm::TableKind::Dictionary && (name == "name" || name == "description" ||
												 name == "ordinal" || name == "activeFlag")) ||
			(kind == Mdm::TableKind::Enum && (name == "label" || name == "description" || name == "code")) ||
			(kind == Mdm::TableKind::Translation && name == "languageCode") ||
			(kind && !Mdm::hasCustomAuditColumns(table) && Mdm::isAuditColumn(name));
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
		if(!validColumnName(definition.name))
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
	if(affected.size() > 1 && change_type && (definition.type.getDimension() != 0 || !definition.type.isCharacterType()))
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

	const bool own_chain = affected.size() > 1 && !operations->isOperationChainStarted();
	const int initial_operation = operations->getCurrentIndex();
	if(own_chain)
		operations->startOperationChain();
	try
	{
		for(auto *field : affected)
		{
			auto *owner = static_cast<Table *>(field->getParentTable());
			operations->registerObject(field, Operation::ObjModified, -1, owner);
			if(field == column && definition.description)
				field->setDiagramDescription(*definition.description);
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
		operations->ignoreOperationChain(true);
		while(operations->getCurrentIndex() > initial_operation)
		{
			operations->undoOperation();
			operations->removeLastOperation();
		}
		operations->ignoreOperationChain(false);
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

Mdm::ColumnDialogResult Mdm::createColumn(QWidget *parent, DatabaseModel *model, OperationList *operations, Table *table)
{
	QDialog form(parent);
	form.setObjectName(QStringLiteral("mdm_column_form"));
	form.setWindowTitle(tr("New column"));
	QFormLayout layout(&form);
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
	type.setCurrentText(QStringLiteral("varchar"));
	QLineEdit length, precision, scale;
	length.setObjectName(QStringLiteral("mdm_column_length"));
	length.setValidator(new QIntValidator(1, 10 * 1024 * 1024, &length));
	precision.setObjectName(QStringLiteral("mdm_column_precision"));
	precision.setValidator(new QIntValidator(1, 1000, &precision));
	scale.setObjectName(QStringLiteral("mdm_column_scale"));
	scale.setValidator(new QIntValidator(0, 1000, &scale));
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
	};
	QObject::connect(&type, &QComboBox::currentTextChanged, &form, show_type_parameters);
	show_type_parameters();
	QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
	auto *advanced = buttons.addButton(tr("Advanced"), QDialogButtonBox::ActionRole);
	layout.addRow(&buttons);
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
		const bool required = isRequiredDictionaryColumn(kind, column_name);
		const auto effectivity_type = effectivityColumnType(kind, column_name);
		if(!effectivity_type.isEmpty())
		{
			QStringList names {column_name};
			for(const auto &name : effectivityColumns())
				if(table->getColumn(name))
					names << name;
			if(mixesEffectivityTypes(names))
			{
				error.setText(tr("Choose Date or Dati effectivity columns for this module."));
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
		auto column = std::make_unique<Column>();
		try
		{
			if(required && column_name == "ordinal")
			{
				const std::vector<OptionalColumnChange> changes {{{{"ordinal"}, {}, &ColumnOptions::ordinal}, true}};
				operations->startOperationChain();
				const auto finish = qScopeGuard([&]() { operations->finishOperationChain(); });
				const auto failure = updateOptionalColumns(model, operations, table, *kind, changes);
				if(!failure.isEmpty())
				{
					error.setText(failure);
					return;
				}
				table->getColumn(column_name)->setDiagramDescription(description.toPlainText());
				table->setModified(true);
				result = ColumnDialogResult::Created;
				form.accept();
				return;
			}
			column->setName(column_name);
			column->setDiagramDescription(description.toPlainText());
			auto column_type = PgSqlType::parseString(type_name);
			if(type_name == "varchar")
				column_type.setLength(length.validator()->locale().toInt(length.text()));
			else if(type_name == "numeric" && precision_value > 0)
			{
				column_type.setLength(precision_value);
				column_type.setPrecision(scale_value);
			}
			column->setType(column_type);
			column->setNotNull(required || !optional.isChecked());
			table->addColumn(column.get());
			operations->registerObject(column.get(), Operation::ObjCreated, -1, table);
			column.release();
			table->setModified(true);
			result = ColumnDialogResult::Created;
			form.accept();
		}
		catch(Exception &failure)
		{
			if(column && column->getParentTable() == table && table->getColumn(column_name) == column.get())
				table->removeObject(column.get());
			error.setText(failure.getErrorMessage());
		}
	});
	name.setFocus();
	form.exec();
	return result;
}

QString Mdm::setColumnMandatory(DatabaseModel *model, OperationList *operations, Column *column, bool mandatory)
{
	auto *source = mainColumn(column);
	return applyColumnDefinition(model, operations, source, {source->getName(), source->getType(), mandatory});
}

bool Mdm::editColumn(QWidget *parent, DatabaseModel *model, OperationList *operations, Column *column, ColumnField field)
{
	auto *source = mainColumn(column);
	QDialog form(parent);
	QFormLayout layout(&form);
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
	const int original_index = original_type.getDimension() == 0 && !original_type.isUserType() ?
								StandardColumnTypes.indexOf(base_type) : -1;
	{
		const QSignalBlocker blocking(&type_choices);
		type_choices.setEditable(false);
		type_choices.clear();
		type_choices.addItems(StandardColumnTypes);
		type_choices.setPlaceholderText(tr("Current type (%1)").arg(original_type.getTypeSql()));
		type_choices.setCurrentIndex(-1);
	}
	type_choices.setCurrentIndex(original_index);
	const auto initial_type = original_index < 0 ? original_type : type.getPgSQLType();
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
	layout.addRow(&buttons);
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
		if(new_name == source->getName() && new_type.isExactTo(source->getType()) && mandatory == source->isNotNull())
		{
			if(description.toPlainText() != source->getDiagramDescription())
			{
				operations->registerObject(source, Operation::ObjModified, -1, source->getParentTable());
				source->setDiagramDescription(description.toPlainText());
				changed = true;
			}
			form.accept();
			return;
		}
		const auto message = applyColumnDefinition(model, operations, source, {new_name, new_type, mandatory, description.toPlainText()});
		if(!message.isEmpty())
		{
			error.setText(message);
			return;
		}
		changed = true;
		form.accept();
	});
	form.exec();
	return changed;
}
