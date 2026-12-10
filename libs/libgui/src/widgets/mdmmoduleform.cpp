/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#include "mdmmoduleform.h"
#include "databasemodel.h"
#include "operationlist.h"
#include <QComboBox>
#include <QCheckBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QRegularExpression>
#include <memory>
#include <stdexcept>

namespace
{

QString tr(const char *text)
{
	return QCoreApplication::translate("MdmModuleForm", text);
}

void require(bool valid, const QString &message)
{
	if(!valid)
		throw std::runtime_error(message.toUtf8().constData());
}

void addTableWithLink(DatabaseModel *model, OperationList *operations, std::unique_ptr<Table> table,
					  Table *owner, std::unique_ptr<Column> column, std::unique_ptr<Constraint> foreign_key)
{
	// Validate and allocate beforehand. Register the edits in dependency order only after
	// the native model has accepted them. This preserves the redo history on validation errors.
	try
	{
		model->addTable(table.get());
		if(owner)
		{
			owner->addColumn(column.get());
			owner->addConstraint(foreign_key.get());
			model->updateTableFKRelationships(owner);
			owner->setModified(true);
		}
	}
	catch(...)
	{
		if(owner)
		{
			if(owner->getObjectIndex(foreign_key.get(), true) >= 0)
				owner->removeObject(foreign_key.get());
			foreign_key->clearDependencies();
			if(owner->getObjectIndex(column.get(), true) >= 0)
				owner->removeObject(column.get());
			model->updateTableFKRelationships(owner);
			owner->setModified(true);
		}
		if(model->getObjectIndex(table.get()) >= 0)
			model->removeTable(table.get());
		throw;
	}

	operations->startOperationChain();
	operations->registerObject(table.release(), Operation::ObjCreated);
	if(owner)
	{
		operations->registerObject(column.release(), Operation::ObjCreated, -1, owner);
		operations->registerObject(foreign_key.release(), Operation::ObjCreated, -1, owner);
	}
	operations->finishOperationChain();
}

}

bool Mdm::createModuleFromDrag(QWidget *parent, DatabaseModel *model, OperationList *operations,
							   Table *start, Kind kind, const QPointF &position, int scene_index)
{
	const bool ownership = kind == Kind::Ownership;
	const bool descriptive = kind == Kind::Descriptive;
	const bool membership = kind == Kind::Membership;
	const bool reference = kind == Kind::Reference;
	const auto starting_module = describe(start);
	const auto source_signature = start->getSignature();
	const QStringList kinds {tr("Module membership"), tr("Ownership"), tr("Descriptive"), tr("Reference")};

	QDialog form(parent);
	form.setObjectName(QStringLiteral("mdm_module_form"));
	form.setWindowTitle(tr("New module through %1").arg(kinds.at(static_cast<int>(kind))));
	QFormLayout layout(&form);
	QLineEdit name, mnemonic, role;
	name.setObjectName(QStringLiteral("mdm_module_name"));
	mnemonic.setObjectName(QStringLiteral("mdm_module_mnemonic"));
	mnemonic.setMaxLength(3);
	role.setObjectName(QStringLiteral("mdm_relationship_role"));

	QComboBox purpose, key_type, required, path_choice;
	QCheckBox outside_path(tr("Outside path"));
	outside_path.setObjectName(QStringLiteral("mdm_outside_path"));
	purpose.setObjectName(QStringLiteral("mdm_module_purpose"));
	key_type.setObjectName(QStringLiteral("mdm_key_type"));
	required.setObjectName(QStringLiteral("mdm_required"));
	path_choice.setObjectName(QStringLiteral("mdm_module_parent"));
	purpose.setPlaceholderText(tr("Choose purpose"));
	if(!descriptive)
	{
		if(membership || reference)
			purpose.addItem(tr("Namespace only (_m)"), QStringLiteral("_m"));
		if(!membership || isNamespace(start))
		{
			purpose.addItem(tr("Business module (no suffix)"), QString());
			purpose.addItem(tr("Registry (_r)"), QStringLiteral("_r"));
		}
	}
	if(!membership || isNamespace(start))
	{
		purpose.addItem(tr("Dictionary (_d)"), QStringLiteral("_d"));
		purpose.addItem(tr("Enum (_e)"), QStringLiteral("_e"));
	}
	purpose.setCurrentIndex(-1);

	key_type.setPlaceholderText(tr("Choose type"));
	key_type.addItems({QStringLiteral("smallint"), QStringLiteral("integer"), QStringLiteral("bigint"),
					   QStringLiteral("uuid"), QStringLiteral("text")});
	key_type.setCurrentIndex(-1);
	required.setPlaceholderText(tr("Choose optionality"));
	required.addItem(tr("Mandatory"), true);
	required.addItem(tr("Optional"), false);
	required.setCurrentIndex(ownership ? 0 : -1);

	if(!membership)
	{
		path_choice.addItem(tr("Root module"), QString());
		for(auto *object : *model->getObjectList(ObjectType::Table))
		{
			auto *table = static_cast<Table *>(object);
			const auto module = describe(table);
			if(table->getSchema() == start->getSchema() && module && isNamespace(table))
				path_choice.addItem(table->getName(), module->fullMnemonic());
		}
	}

	QLabel source_label(source_signature), path_label, preview, error;
	for(auto *label : {&source_label, &path_label, &preview, &error})
		label->setTextFormat(Qt::PlainText);
	error.setObjectName(QStringLiteral("mdm_form_error"));
	error.setWordWrap(true);
	preview.setObjectName(QStringLiteral("mdm_name_preview"));
	path_label.setObjectName(QStringLiteral("mdm_path"));
	const auto current_path = [&]() {
		return (reference || outside_path.isChecked()) ? path_choice.currentData().toString() :
						   (starting_module ? starting_module->fullMnemonic() : QString());
	};
	const auto table_name = [&]() {
		const QString path = current_path();
		return (path.isEmpty() ? QString() : path + '_') + name.text().trimmed() + purpose.currentData().toString();
	};
	const auto update_preview = [&]() {
		const auto path = current_path();
		path_label.setText(path.isEmpty() ? tr("Root") : path);
		preview.setText(tr("Table %1 · PK %2").arg(table_name(), path + mnemonic.text() + '_'));
	};

	layout.addRow(tr("Starting module"), &source_label);
	if(ownership)
		layout.addRow(&outside_path);
	if(!membership)
	{
		layout.addRow(tr("Namespace"), &path_choice);
		layout.setRowVisible(&path_choice, reference);
	}
	layout.addRow(tr("Path"), &path_label);
	layout.addRow(tr("Module name"), &name);
	layout.addRow(tr("Local mnemonic"), &mnemonic);
	layout.addRow(tr("Purpose"), &purpose);
	layout.addRow(tr("Primary key type"), &key_type);
	if(!membership)
	{
		layout.addRow(tr("Foreign key"), &required);
		layout.addRow(tr("Role (optional)"), &role);
	}
	layout.addRow(&preview);
	layout.addRow(&error);
	QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
	layout.addRow(&buttons);
	QObject::connect(&buttons, &QDialogButtonBox::rejected, &form, &QDialog::reject);
	QObject::connect(&name, &QLineEdit::textChanged, &form, update_preview);
	QObject::connect(&mnemonic, &QLineEdit::textChanged, &form, update_preview);
	QObject::connect(&purpose, &QComboBox::currentIndexChanged, &form, update_preview);
	QObject::connect(&path_choice, &QComboBox::currentIndexChanged, &form, update_preview);
	QObject::connect(&outside_path, &QCheckBox::toggled, &form, [&](bool checked) {
		layout.setRowVisible(&path_choice, reference || checked);
		update_preview();
	});
	update_preview();

	QObject::connect(&buttons, &QDialogButtonBox::accepted, &form, [&]() {
		try
		{
			require(!model->isProtected() && model->getTable(source_signature) == start,
					tr("The starting module is no longer available for editing."));
			require(starting_module.has_value(), tr("The starting table needs a primary key with an MDM mnemonic."));
			require(purpose.currentIndex() >= 0 && key_type.currentIndex() >= 0,
					tr("Choose the module purpose and primary key type."));
			static const QRegularExpression name_pattern(QStringLiteral("^[A-Za-z][A-Za-z0-9_]*$"));
			static const QRegularExpression mnemonic_pattern(QStringLiteral("^[A-Za-z][A-Za-z0-9]{2}$"));
			require(name_pattern.match(name.text().trimmed()).hasMatch(), tr("Enter a module name beginning with a letter."));
			require(mnemonic_pattern.match(mnemonic.text()).hasMatch(), tr("Enter a three-character mnemonic beginning with a letter."));
			const auto path = current_path();
			require(!outside_path.isChecked() || path != starting_module->fullMnemonic(),
					tr("Choose a namespace outside the starting module's path."));
			const auto full = path + mnemonic.text();
			const auto physical_name = table_name();
			require(physical_name.size() <= BaseObject::ObjectNameMaxLength && full.size() < BaseObject::ObjectNameMaxLength,
					tr("The generated table or key name is longer than PostgreSQL allows."));
			bool ambiguous = false;
			require(path.isEmpty() || findModule(model, start->getSchema(), path), tr("The module path has no unique parent in this schema."));
			const auto suffix = purpose.currentData().toString();
			require(!suffix.isEmpty() || !QRegularExpression(QStringLiteral("_[medr]$")).match(physical_name).hasMatch(),
					tr("Select the corresponding purpose to use a reserved module suffix."));
			const auto *same_mnemonic = findModule(model, start->getSchema(), full, &ambiguous);
			require(!same_mnemonic && !ambiguous, tr("This full mnemonic is already in use in the schema."));
			require(membership || required.currentIndex() >= 0, tr("Select whether the foreign key is mandatory."));
			const auto role_name = role.text().trimmed();
			require(role_name.isEmpty() || name_pattern.match(role_name).hasMatch(), tr("The role must begin with a letter."));

			auto table = std::make_unique<Table>();
			table->setName(physical_name);
			table->setSchema(start->getSchema());
			table->setPosition(position);
			table->setSceneIndex(scene_index);
			if(isNamespace(table.get()))
				table->setCollapseMode(BaseTable::AllAttribsCollapsed);
			require(!model->getTable(table->getSignature()) &&
					!model->getObject(table->getSignature(), ObjectType::View) &&
					!model->getObject(table->getSignature(), ObjectType::ForeignTable),
					tr("The generated table name is already in use in the schema."));
			auto key = std::make_unique<Column>();
			key->setName(full + '_');
			key->setType(PgSqlType(key_type.currentText()));
			key->setNotNull(true);
			auto primary = std::make_unique<Constraint>();
			primary->setName(QStringLiteral("pk_") + mnemonic.text());
			primary->setConstraintType(ConstraintType::PrimaryKey);
			primary->addColumn(key.get(), Constraint::SourceCols);
			table->addColumn(key.get());
			key.release();
			table->addConstraint(primary.get());
			primary.release();

			std::unique_ptr<Column> column;
			std::unique_ptr<Constraint> foreign_key;
			Table *owner = nullptr;
			if(!membership)
			{
				owner = ownership ? table.get() : start;
				require(!isNamespace(owner) && !owner->isProtected(), tr("The foreign key needs an editable, data-bearing owner."));
				Table *target = ownership ? physicalTarget(model, start) : table.get();
				if(reference && isNamespace(table.get()))
					target = physicalTarget(model, findModule(model, start->getSchema(), path));
				const auto target_module = describe(target);
				require(target_module.has_value(), tr("The reference needs a data-bearing ancestor with an MDM primary key."));
				require(!reference || !isDictionary(target) || target_module->path != starting_module->fullMnemonic(),
						tr("Use Descriptive for a dictionary or enum in the starting module's immediate path."));

				const auto fk_name = foreignKeyColumn(target_module->key->getName(), kind, role_name);
				require(fk_name.size() <= BaseObject::ObjectNameMaxLength && !owner->getColumn(fk_name),
						tr("The generated foreign key column is too long or already exists. Choose a different role."));
				const auto constraint_name = QStringLiteral("fk_") + fk_name.left(BaseObject::ObjectNameMaxLength - 3);
				require(!owner->getObject(constraint_name, ObjectType::Constraint), tr("The generated constraint name already exists."));
				column = std::make_unique<Column>();
				column->setName(fk_name);
				auto type = target_module->key->getType();
				column->setType(type.isSerialType() ? type.getAliasType() : type);
				column->setNotNull(required.currentData().toBool());
				QString namespace_target;
				if(reference && isNamespace(table.get()))
					namespace_target = full;
				else if(ownership && outside_path.isChecked() && isNamespace(start))
					namespace_target = starting_module->fullMnemonic();
				recordLinkIntent(column.get(), outside_path.isChecked(), namespace_target);
				foreign_key = std::make_unique<Constraint>();
				foreign_key->setName(constraint_name);
				foreign_key->setConstraintType(ConstraintType::ForeignKey);
				foreign_key->setReferencedTable(target);
				foreign_key->addColumn(column.get(), Constraint::SourceCols);
				foreign_key->addColumn(target_module->key, Constraint::ReferencedCols);
				if(ownership)
					foreign_key->setActionType(ActionType(ActionType::Cascade), Constraint::DeleteAction);
			}
			addTableWithLink(model, operations, std::move(table), owner, std::move(column), std::move(foreign_key));
			form.accept();
		}
		catch(const std::runtime_error &failure)
		{
			error.setText(QString::fromUtf8(failure.what()));
		}
		catch(Exception &failure)
		{
			error.setText(failure.getErrorMessage());
		}
	});
	name.setFocus();
	return form.exec() == QDialog::Accepted;
}
