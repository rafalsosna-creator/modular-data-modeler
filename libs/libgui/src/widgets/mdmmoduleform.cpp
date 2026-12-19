/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#include "mdmmoduleform.h"
#include "mdmrelationshipform.h"
#include "mdmstandardcolumns.h"
#include "mdmconstraints.h"
#include "databasemodel.h"
#include "index.h"
#include "operationlist.h"
#include "objectsscene.h"
#include <QButtonGroup>
#include <QComboBox>
#include <QCheckBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QListWidget>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QSignalBlocker>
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

std::unique_ptr<Table> makeModuleTable(DatabaseModel *model, BaseObject *schema, const QString &physical_name,
									   const QString &primary_name, Mdm::TableKind kind, const QPointF &position,
									   int scene_index, const QString &description)
{
	auto table = std::make_unique<Table>();
	table->setName(physical_name);
	table->setDiagramDescription(description);
	table->setSchema(schema);
	table->setPosition(ObjectsScene::isAlignObjectsToGrid() ? ObjectsScene::alignPointToGrid(position) : position);
	table->setSceneIndex(scene_index);
	if(Mdm::isNamespace(table.get()))
		table->setCollapseMode(BaseTable::AllAttribsCollapsed);
	require(!Mdm::relationNameExists(model, schema, physical_name),
			tr("The generated table name is already in use in the schema."));
	require(primary_name != physical_name && !Mdm::relationNameExists(model, schema, primary_name),
			tr("The generated primary key index name is already in use in the schema."));
	auto key = std::make_unique<Column>();
	key->setName(primary_name);
	key->setType(PgSqlType(Mdm::primaryKeyType(kind)));
	key->setNotNull(true);
	auto primary = std::make_unique<Constraint>();
	primary->setName(primary_name);
	primary->setConstraintType(ConstraintType::PrimaryKey);
	primary->addColumn(key.get(), Constraint::SourceCols);
	table->addColumn(key.get(), 0);
	key.release();
	table->addConstraint(primary.get());
	primary.release();
	return table;
}

void addTableWithLink(DatabaseModel *model, OperationList *operations, std::unique_ptr<Table> table,
					  Table *owner, std::unique_ptr<Column> column, std::unique_ptr<Constraint> foreign_key,
					  std::unique_ptr<Index> index, std::unique_ptr<Table> default_root, bool no_overlap)
{
	// Validate and allocate beforehand. Register the edits in dependency order only after
	// the native model has accepted them. This preserves the redo history on validation errors.
	try
	{
		if(default_root)
			model->addTable(default_root.get());
		model->addTable(table.get());
		if(owner)
		{
			owner->addColumn(column.get());
			owner->addConstraint(foreign_key.get());
			owner->addIndex(index.get());
			model->updateTableFKRelationships(owner);
			owner->setModified(true);
		}
	}
	catch(...)
	{
		if(owner)
		{
			if(owner->getObjectIndex(index.get(), true) >= 0)
				owner->removeObject(index.get());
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
		if(default_root && model->getObjectIndex(default_root.get()) >= 0)
			model->removeTable(default_root.get());
		throw;
	}

	const int initial_operation = operations->getCurrentIndex();
	auto *module = table.get();
	const bool start_chain = !operations->isOperationChainStarted();
	if(start_chain)
		operations->startOperationChain();
	if(default_root)
		operations->registerObject(default_root.release(), Operation::ObjCreated);
	operations->registerObject(table.release(), Operation::ObjCreated);
	if(owner)
	{
		operations->registerObject(column.release(), Operation::ObjCreated, -1, owner);
		operations->registerObject(foreign_key.release(), Operation::ObjCreated, -1, owner);
		operations->registerObject(index.release(), Operation::ObjCreated, -1, owner);
	}
	try
	{
		if(no_overlap)
		{
			Mdm::syncEffectivityConstraint(model, operations, module, true);
			module->setModified(true);
		}
	}
	catch(...)
	{
		if(!start_chain)
			throw;
		operations->finishOperationChain();
		if(operations->getCurrentIndex() > initial_operation)
		{
			operations->undoOperation();
			operations->removeLastOperation();
		}
		throw;
	}
	if(start_chain)
		operations->finishOperationChain();
}

}

void Mdm::createLanguageExtension(DatabaseModel *model, OperationList *operations, Table *owner,
								  const QStringList &columns, const QPointF &position, int scene_index,
								  const QString &description)
{
	require(!model->isProtected() && canTranslate(owner) && owner->getDatabase() == model &&
			!owner->isProtected() && !owner->getSchema()->isProtected(),
			tr("Choose a data-bearing module to translate."));
	require(!languageExtensionOf(owner), tr("The module already has a language extension."));
	const auto mnemonic = describe(owner)->fullMnemonic();
	const auto name = translationTableName(owner->getName());
	const auto primary = mnemonic + QStringLiteral("_l_");
	require(name.toUtf8().size() <= BaseObject::ObjectNameMaxLength &&
			primary.toUtf8().size() <= BaseObject::ObjectNameMaxLength,
			tr("The generated table or key name is longer than PostgreSQL allows."));

	QStringList ordered_columns;
	for(const auto &column : columns)
		require(isTranslatableColumn(owner, owner->getColumn(column)),
				tr("The selected column %1 is no longer available for translation.").arg(column));
	for(const auto &group : optionalColumnGroups(TableKind::Translation, owner))
		if(columns.contains(group.names.front()))
			ordered_columns << group.names.front();

	auto table = makeModuleTable(model, owner->getSchema(), name, primary, TableKind::Translation, position,
								 scene_index, description);
	addStandardColumns(model, table.get(), TableKind::Translation, mnemonic, {}, owner, ordered_columns);
	addTableWithLink(model, operations, std::move(table), nullptr, {}, {}, {}, {}, false);
}

bool Mdm::updateLanguageExtension(DatabaseModel *model, OperationList *operations, Table *owner,
								  const QStringList &columns, const std::optional<QString> &description)
{
	auto *extension = languageExtensionOf(owner);
	require(!model->isProtected() && extension && owner->getDatabase() == model && !owner->isProtected() &&
			!extension->isProtected() && !owner->getSchema()->isProtected(),
			tr("The language extension is unavailable or protected."));
	for(const auto &column : columns)
		require(isTranslatableColumn(owner, owner->getColumn(column)),
				tr("The selected column %1 is no longer available for translation.").arg(column));

	std::vector<OptionalColumnChange> changes;
	for(auto &group : optionalColumnGroups(TableKind::Translation, owner))
	{
		const auto &name = group.names.front();
		const bool selected = columns.contains(name);
		auto *existing = extension->getColumn(name);
		if(selected != bool(existing) || (selected && existing->isNotNull()))
			changes.push_back({std::move(group), selected});
	}
	const bool change_description = description && *description != extension->getDiagramDescription();
	if(changes.empty() && !change_description)
		return false;

	operations->startOperationChain(true);
	const auto finish = qScopeGuard([&]() { operations->finishOperationChain(); });
	if(!changes.empty())
	{
		const auto result = updateOptionalColumns(model, operations, extension, TableKind::Translation, changes);
		require(result.isEmpty(), result);
	}
	if(change_description)
	{
		operations->registerObject(extension, Operation::ObjModified);
		extension->setDiagramDescription(*description);
	}
	extension->setModified(true);
	return true;
}

Table *Mdm::createModule(DatabaseModel *model, OperationList *operations, BaseObject *schema,
						 const QPointF &position, int scene_index, const ModuleCreation &definition)
{
	const auto &origin = definition.origin;
	auto *start = origin ? origin->table : nullptr;
	const auto starting_module = describe(start);
	const auto kind = origin ? std::optional<Kind>(origin->kind) : std::nullopt;
	const bool ownership = kind == Kind::Ownership;
	const bool outside_path = ownership && origin->outside_path;
	const bool reference = kind == Kind::Reference;
	const bool physical_link = origin && kind != Kind::Membership;
	const auto selected = definition.kind;
	require(!model->isProtected() && schema && !schema->isProtected(), tr("Choose an editable schema."));
	require(!origin || (starting_module && start->getDatabase() == model), tr("Choose a local starting module with an MDM primary key."));
	require(!origin || !isExternal(start) || outside_path, tr("External tables can only be targets of Reference and Ownership outside path."));
	require(!starting_module || kind != Kind::Membership || !isLanguageExtension(start), tr("Module membership needs two modules."));
	require(kind != Kind::Descriptive || selected == TableKind::Dictionary || selected == TableKind::Enum,
			tr("Descriptive needs a dictionary or enum as its structural child."));
	require(selected != TableKind::Translation, tr("Choose a data-bearing module to translate."));
	require(selected != TableKind::Namespace || !physical_link || reference, tr("Choose a module kind supported by this relationship."));
	static const QRegularExpression name_pattern(QStringLiteral("^[a-z][A-Za-z0-9]*$"));
	static const QRegularExpression mnemonic_pattern(QStringLiteral("^[A-Za-z][A-Za-z0-9]{2}$"));
	require(name_pattern.match(definition.name.trimmed()).hasMatch(),
			tr("Use camelCase without underscores for the module name."));
	require(mnemonic_pattern.match(definition.mnemonic).hasMatch(), tr("Enter a three-character mnemonic beginning with a letter."));
	const auto path = definition.path;
	require(!outside_path || path != starting_module->fullMnemonic(),
			tr("Choose a namespace outside the starting module's path."));
	const auto full = path + definition.mnemonic;
	const auto physical_name = (path.isEmpty() ? QString() : path + '_') + definition.name.trimmed() + tableSuffix(selected);
	const auto primary_name = full + '_';
	require(physical_name.size() <= BaseObject::ObjectNameMaxLength && primary_name.size() <= BaseObject::ObjectNameMaxLength,
			tr("The generated table or key name is longer than PostgreSQL allows."));
	auto *path_parent = findModule(model, schema, path);
	std::unique_ptr<Table> new_root;
	const bool selected_root = definition.selected_root;
	if(selected_root && !path.isEmpty())
	{
		auto *root = defaultRoot(model, nullptr, path);
		require(root, tr("The selected root module is unavailable."));
		new_root = makeRootMirror(model, schema, root);
		path_parent = new_root ? new_root.get() : defaultRoot(model, schema, path);
	}
	require(path.isEmpty() || (path_parent && !isExternal(path_parent)), tr("The module path has no unique local parent in this schema."));
	require(selected != TableKind::Business || !QRegularExpression(QStringLiteral("_[medrl]$")).match(physical_name).hasMatch(),
			tr("Select the corresponding table type to use a reserved module suffix."));
	bool ambiguous = false;
	const auto *same_mnemonic = findModule(model, schema, full, &ambiguous);
	require(!same_mnemonic && !ambiguous, tr("This full mnemonic is already in use in the schema."));
	require(!findModuleByName(model, schema, path, definition.name.trimmed()),
			tr("This module name is already in use in this namespace."));
	const auto role_name = definition.role.trimmed();
	static const QRegularExpression role_pattern(QStringLiteral("^[a-z][A-Za-z0-9]*$"));
	require(role_name.isEmpty() || role_pattern.match(role_name).hasMatch(),
			tr("Use camelCase without underscores for the label."));

	auto table = makeModuleTable(model, schema, physical_name, primary_name, selected, position,
								 scene_index, definition.description);
	if(definition.diagram_size.isValid())
	{
		auto layout = table->getDiagramLayout();
		layout.table_size = definition.diagram_size;
		table->setDiagramLayout(layout);
	}
	const auto &options = definition.fields;
	addStandardColumns(model, table.get(), selected, full, options, nullptr, {});
	const bool add_no_overlap = (selected == TableKind::Business || selected == TableKind::Dictionary) &&
			definition.no_overlap && hasEffectivityPair(options.effectivity);
	if(add_no_overlap)
	{
		const auto constrain_name = effectivityConstraintName(table.get());
		require(constrain_name.size() <= BaseObject::ObjectNameMaxLength && constrain_name != physical_name &&
				!relationNameExists(model, schema, constrain_name), tr("The generated effectivity constraint name is invalid or already in use."));
	}

	std::unique_ptr<Column> column;
	std::unique_ptr<Constraint> foreign_key;
	std::unique_ptr<Index> fk_index;
	Table *owner = nullptr;
	if(physical_link)
	{
		owner = ownership ? table.get() : start;
		require(!isNamespace(owner) && !owner->isProtected(), tr("The foreign key needs an editable, data-bearing owner."));
		Table *target = ownership ? physicalTarget(model, start) : table.get();
		if(reference && isNamespace(table.get()))
			target = physicalTarget(model, path_parent);
		const auto target_module = describe(target);
		require(target_module.has_value(), tr("The reference needs a data-bearing ancestor with an MDM primary key."));
		require(!reference || !isDictionary(target) || target_module->path != starting_module->fullMnemonic(),
				tr("Use Descriptive for a dictionary or enum in the starting module's immediate path."));

		const auto fk_name = foreignKeyColumn(target_module->key->getName(), *kind, role_name);
		require(fk_name.size() <= BaseObject::ObjectNameMaxLength && !owner->getColumn(fk_name),
				tr("The generated foreign key column is too long or already exists. Choose a different suffix."));
		const auto source_mnemonic = ownership ? full : starting_module->fullMnemonic();
		const auto constraint_name = foreignKeyConstraintName(source_mnemonic, fk_name);
		require(constraint_name.size() <= BaseObject::ObjectNameMaxLength,
				tr("The generated foreign key constraint name is longer than PostgreSQL allows. Choose a shorter suffix."));
		require(!owner->getObject(constraint_name, ObjectType::Constraint), tr("The generated constraint name already exists."));
		const auto index_name = foreignKeyIndexName(constraint_name);
		require(index_name != physical_name && index_name != primary_name &&
				index_name.toUtf8().size() <= BaseObject::ObjectNameMaxLength &&
				!relationNameExists(model, owner->getSchema(), index_name),
				tr("The generated foreign key index name is invalid or already in use."));
		column = std::make_unique<Column>();
		column->setName(fk_name);
		auto type = target_module->key->getType();
		column->setType(type.isSerialType() ? type.getAliasType() : type);
		column->setNotNull(definition.mandatory);
		QString namespace_target;
		if(reference && isNamespace(table.get()))
			namespace_target = full;
		else if(ownership && outside_path && isNamespace(start))
			namespace_target = starting_module->fullMnemonic();
		recordLinkIntent(column.get(), outside_path, namespace_target);
		foreign_key = std::make_unique<Constraint>();
		foreign_key->setName(constraint_name);
		foreign_key->setConstraintType(ConstraintType::ForeignKey);
		foreign_key->setReferencedTable(target);
		foreign_key->addColumn(column.get(), Constraint::SourceCols);
		foreign_key->addColumn(target_module->key, Constraint::ReferencedCols);
		if(ownership)
			foreign_key->setActionType(ActionType(ActionType::Cascade), Constraint::DeleteAction);
		fk_index = makeForeignKeyIndex(constraint_name, column.get());
	}
	auto *created = table.get();
	addTableWithLink(model, operations, std::move(table), owner, std::move(column), std::move(foreign_key),
					 std::move(fk_index), std::move(new_root), add_no_overlap);
	if(selected_root)
		setLastRootMnemonic(model, path.isEmpty() ? QStringLiteral("") : path);
	return created;
}

bool Mdm::createModule(QWidget *parent, DatabaseModel *model, OperationList *operations,
					   BaseObject *initial_schema, const QPointF &position, int scene_index,
					   std::optional<DragOrigin> origin, Table *translation_target)
{
	const bool standalone = !origin;
	Table *start = origin ? origin->table : nullptr;
	const auto kind = origin ? std::optional<Kind>(origin->kind) : std::nullopt;
	const bool ownership = kind == Kind::Ownership;
	const bool descriptive = kind == Kind::Descriptive;
	const bool outside_path_selected = ownership && origin->outside_path;
	const bool membership = kind == Kind::Membership;
	const bool reference = kind == Kind::Reference;
	const bool physical_link = origin && !membership;
	const auto starting_module = describe(start);
	const auto source_signature = start ? start->getSignature() : QString();
	const QStringList kinds {tr("Module membership"), tr("Ownership"), tr("Descriptive"), tr("Reference")};
	const QPointer<Table> extension = languageExtensionOf(translation_target);
	bool changed = false;

	QDialog form(parent);
	form.setObjectName(QStringLiteral("mdm_module_form"));
	if(translation_target)
		form.setWindowTitle(extension ? tr("Edit language extension") : tr("New language extension"));
	else if(outside_path_selected)
		form.setWindowTitle(tr("New module through Ownership outside path"));
	else
		form.setWindowTitle(kind ? tr("New module through %1").arg(kinds.at(static_cast<int>(*kind))) : tr("New module"));
	QFormLayout layout(&form);
	QLineEdit name, mnemonic, role;
	QPlainTextEdit diagram_description(extension ? extension->getDiagramDescription() : QString());
	diagram_description.setObjectName(QStringLiteral("mdm_table_description"));
	diagram_description.setMaximumHeight(64);
	name.setObjectName(QStringLiteral("mdm_module_name"));
	mnemonic.setObjectName(QStringLiteral("mdm_module_mnemonic"));
	mnemonic.setMaxLength(3);
	role.setObjectName(QStringLiteral("mdm_relationship_role"));

	QComboBox schema_choice, path_choice, translated_table;
	QLabel key_type;
	QWidget purpose_buttons;
	QGridLayout purpose_layout(&purpose_buttons);
	purpose_layout.setContentsMargins(0, 0, 0, 0);
	QButtonGroup purpose(&form);
	purpose.setObjectName(QStringLiteral("mdm_module_purpose"));
	const struct { TableKind kind; QString label; bool enabled; } purposes[] = {
		{TableKind::Business, tr("Business"), !descriptive},
		{TableKind::Dictionary, tr("Dictionary (_d)"), true},
		{TableKind::Enum, tr("Enum (_e)"), true},
		{TableKind::Register, tr("Register (_r)"), !descriptive},
		{TableKind::Translation, tr("Translation (_l)"), standalone || (ownership && !outside_path_selected && starting_module && !isNamespace(start))},
		{TableKind::Namespace, tr("Namespace (_m)"), standalone || membership || reference}
	};
	int slot = 0;
	for(const auto &item : purposes)
	{
		if(item.kind == TableKind::Translation && !item.enabled)
			continue;
		const int index = static_cast<int>(item.kind);
		auto *button = new QRadioButton(item.label, &purpose_buttons);
		const bool enabled = item.enabled && (!translation_target || item.kind == TableKind::Translation);
		button->setEnabled(enabled);
		purpose.addButton(button, index);
		purpose_layout.addWidget(button, slot / 3, slot % 3);
		++slot;
		if(enabled && purpose.checkedId() < 0)
			button->setChecked(true);
	}
	const auto table_kind = [&]() { return static_cast<TableKind>(purpose.checkedId()); };
	const auto translating = [&]() { return table_kind() == TableKind::Translation; };
	QCheckBox mandatory(tr("Mandatory"));
	mandatory.setObjectName(QStringLiteral("mdm_mandatory"));
	mandatory.setChecked(ownership || descriptive);
	QCheckBox outside_path(tr("Outside path"));
	outside_path.setObjectName(QStringLiteral("mdm_outside_path"));
	outside_path.setChecked(outside_path_selected);
	outside_path.setEnabled(!outside_path_selected);
	key_type.setObjectName(QStringLiteral("mdm_key_type"));
	schema_choice.setObjectName(QStringLiteral("mdm_schema"));
	path_choice.setObjectName(QStringLiteral("mdm_module_parent"));
	translated_table.setObjectName(QStringLiteral("mdm_translated_table"));
	translated_table.setPlaceholderText(tr("Choose the table to translate"));

	if(standalone)
	{
		for(auto *schema : *model->getObjectList(ObjectType::Schema))
		{
			if(!schema->isProtected() && (!schema->isSystemObject() || schema->getName() == QStringLiteral("public")))
				schema_choice.addItem(schema->getName(), schema->getSignature());
		}
		const int index = initial_schema ? schema_choice.findData(initial_schema->getSignature()) : -1;
		if(index >= 0)
			schema_choice.setCurrentIndex(index);
	}
	const auto selected_schema = [&]() -> BaseObject * {
		if(!standalone)
			return initial_schema;
		return model->getObject(schema_choice.currentData().toString(), ObjectType::Schema);
	};
	constexpr int root_path_role = Qt::UserRole + 1;
	const auto populate_paths = [&]() {
		const QSignalBlocker blocker(&path_choice);
		const auto previous = path_choice.currentData();
		const bool previous_root = path_choice.currentData(root_path_role).toBool();
		path_choice.clear();
		const bool namespace_child = standalone && table_kind() == TableKind::Namespace;
		int preferred = 0;
		if(table_kind() != TableKind::Namespace)
			for(auto *root : defaultRoots(model))
			{
				const auto mnemonic = describe(root)->mnemonic;
				const auto index = path_choice.count();
				path_choice.addItem(tr("Root %1 (%2)").arg(root->getName().chopped(2), mnemonic), mnemonic);
				path_choice.setItemData(index, true, root_path_role);
				if(mnemonic == lastRootMnemonic(model))
					preferred = index;
			}
		const auto no_root_index = path_choice.count();
		const auto last_root = lastRootMnemonic(model);
		if(!last_root.isNull() && last_root.isEmpty())
			preferred = no_root_index;
		path_choice.addItem(tr("No root module"), QStringLiteral(""));
		path_choice.setItemData(no_root_index, no_root_index > 0, root_path_role);
		const auto *schema = selected_schema();
		for(auto *object : *model->getObjectList(ObjectType::Table))
		{
			auto *table = static_cast<Table *>(object);
			const auto module = describe(table);
			if(table->getSchema() == schema && module && !isExternal(table) && !isDefaultRoot(table) && (namespace_child || isNamespace(table)))
				path_choice.addItem(QStringLiteral("%1 (%2)").arg(table->getName(), module->fullMnemonic()), module->fullMnemonic());
		}
		for(int index = 0; index < path_choice.count(); ++index)
			if(path_choice.itemData(index) == previous && path_choice.itemData(index, root_path_role).toBool() == previous_root)
			{
				preferred = index;
				break;
			}
		path_choice.setCurrentIndex(preferred);
	};
	if(standalone || reference || ownership)
		populate_paths();
	const auto populate_translation_owners = [&]() {
		const QSignalBlocker blocker(&translated_table);
		const auto previous = translated_table.currentData();
		translated_table.clear();
		for(auto *object : *model->getObjectList(ObjectType::Table))
		{
			auto *table = static_cast<Table *>(object);
			const auto module = describe(table);
			if(module && canTranslate(table) && !table->isProtected() && table->getSchema() == selected_schema() &&
					(translation_target ? table == translation_target : standalone || start == table))
				translated_table.addItem(QStringLiteral("%1 [%2]").arg(table->getName(), module->mnemonic), table->getSignature());
		}
		translated_table.setCurrentIndex(standalone && !translation_target ? translated_table.findData(previous) : 0);
	};
	const auto translation_owner = [&]() { return model->getTable(translated_table.currentData().toString()); };
	populate_translation_owners();

	QLabel standard_columns;
	standard_columns.setWordWrap(true);
	standard_columns.setTextFormat(Qt::PlainText);
	QCheckBox description(tr("description")), enum_description(tr("description")), ordinal(tr("ordinal")),
		active_flag(tr("activeFlag"));
	QCheckBox business_changes(tr("Last-change audit (stdusr_changed and changedDati)"));
	QCheckBox register_changes(business_changes.text());
	business_changes.setChecked(true);
	description.setChecked(true);
	ordinal.setChecked(true);
	active_flag.setChecked(true);
	description.setObjectName(QStringLiteral("mdm_optional_description"));
	enum_description.setObjectName(QStringLiteral("mdm_optional_enum_description"));
	ordinal.setObjectName(QStringLiteral("mdm_optional_ordinal"));
	active_flag.setObjectName(QStringLiteral("mdm_optional_active"));
	business_changes.setObjectName(QStringLiteral("mdm_business_last_change"));
	register_changes.setObjectName(QStringLiteral("mdm_register_last_change"));
	QWidget effectivity_options;
	QGridLayout effectivity_layout(&effectivity_options);
	effectivity_layout.setContentsMargins(0, 0, 0, 0);
	QCheckBox unique_effectivity(tr("UNIQUE"), &effectivity_options);
	unique_effectivity.setObjectName(QStringLiteral("mdm_optional_effectivity_unique"));
	unique_effectivity.setChecked(true);
	QCheckBox no_overlap(tr("No overlap"), &effectivity_options);
	no_overlap.setObjectName(QStringLiteral("mdm_optional_no_overlap"));
	no_overlap.setChecked(true);
	std::vector<QCheckBox *> effectivity_columns;
	std::vector<std::pair<QCheckBox *, QCheckBox *>> effectivity_checkboxes;
	for(const auto &column : effectivityColumns())
	{
		auto *include = new QCheckBox(column, &effectivity_options);
		include->setObjectName("mdm_optional_" + column);
		auto *not_null = new QCheckBox(tr("NOT NULL"), &effectivity_options);
		not_null->setObjectName("mdm_optional_not_null_" + column);
		not_null->setAccessibleName(tr("%1 NOT NULL").arg(column));
		not_null->setEnabled(false);
		QObject::connect(include, &QCheckBox::toggled, not_null, &QCheckBox::setEnabled);
		const int index = static_cast<int>(effectivity_checkboxes.size());
		effectivity_layout.addWidget(include, index / 2, (index % 2) * 2);
		effectivity_layout.addWidget(not_null, index / 2, (index % 2) * 2 + 1);
		effectivity_checkboxes.emplace_back(include, not_null);
		effectivity_columns.push_back(include);
	}
	effectivity_layout.addWidget(&unique_effectivity, 2, 0, 1, 4);
	effectivity_layout.addWidget(&no_overlap, 3, 0, 1, 4);
	configureEffectivityOptions(effectivity_columns, &unique_effectivity, &no_overlap);
	QListWidget translated_columns;
	translated_columns.setObjectName(QStringLiteral("mdm_translated_columns"));
	translated_columns.setMaximumHeight(135);
	const auto populate_translated_columns = [&]() {
		translated_columns.clear();
		if(auto *owner = translation_owner())
		{
			for(auto *object : *owner->getObjectList(ObjectType::Column))
			{
				auto *column = static_cast<Column *>(object);
				if(!isTranslatableColumn(owner, column))
					continue;
				const auto type = column->getType().getTypeSql();
				auto *entry = new QListWidgetItem(QStringLiteral("%1 (%2)").arg(column->getName(), type), &translated_columns);
				entry->setData(Qt::UserRole, column->getName());
				entry->setCheckState(extension && extension->getColumn(column->getName()) ? Qt::Checked : Qt::Unchecked);
			}
		}
	};
	populate_translated_columns();
	const auto selected_translations = [&]() {
		QStringList selected;
		for(int row = 0; row < translated_columns.count(); ++row)
		{
			const auto *item = translated_columns.item(row);
			if(item->checkState() == Qt::Checked)
				selected << item->data(Qt::UserRole).toString();
		}
		return selected;
	};

	QLabel source_label(source_signature), path_label, preview, error;
	for(auto *label : {&source_label, &path_label, &preview, &error})
		label->setTextFormat(Qt::PlainText);
	error.setObjectName(QStringLiteral("mdm_form_error"));
	error.setWordWrap(true);
	preview.setObjectName(QStringLiteral("mdm_name_preview"));
	path_label.setObjectName(QStringLiteral("mdm_path"));
	const auto current_path = [&]() {
		if(!standalone && !reference && !outside_path.isChecked())
			return starting_module ? starting_module->fullMnemonic() : QString();
		return path_choice.currentData().toString();
	};
	const auto table_name = [&]() {
		if(translating())
		{
			auto *owner = translation_owner();
			return owner ? translationTableName(owner->getName()) : QString();
		}
		const QString path = current_path();
		return (path.isEmpty() ? QString() : path + '_') + name.text().trimmed() + tableSuffix(table_kind());
	};
	const auto update_preview = [&]() {
		if(translating())
		{
			const auto owner = describe(translation_owner());
			preview.setText(owner ? tr("Table %1 · PK %2").arg(table_name(), owner->fullMnemonic() + "_l_") : QString());
			return;
		}
		const auto path = current_path();
		path_label.setText(path.isEmpty() ? tr("Root") : path);
		preview.setText(tr("Table %1 · PK %2").arg(table_name(), path + mnemonic.text() + '_'));
	};

	if(standalone && !translation_target)
		layout.addRow(tr("Schema"), &schema_choice);
	else if(!translation_target)
		layout.addRow(tr("Starting module"), &source_label);
	layout.addRow(tr("Module name"), &name);
	layout.addRow(tr("Local mnemonic"), &mnemonic);
	layout.addRow(tr("Description"), &diagram_description);
	layout.addRow(tr("Table type"), &purpose_buttons);
	layout.setRowVisible(&purpose_buttons, !translation_target);
	layout.addRow(tr("Table to translate"), &translated_table);
	if(ownership)
		layout.addRow(&outside_path);
	if(standalone || reference || ownership)
	{
		layout.addRow(tr("Namespace"), &path_choice);
		layout.setRowVisible(&path_choice, standalone || reference || outside_path.isChecked());
	}
	layout.addRow(tr("Path"), &path_label);
	layout.addRow(tr("Primary key type"), &key_type);
	if(physical_link)
	{
		layout.addRow(&mandatory);
		layout.addRow(tr("Label"), &role);
	}
	layout.addRow(tr("Standard columns"), &standard_columns);
	for(auto *option : {&description, &enum_description, &ordinal, &active_flag, &business_changes, &register_changes})
		layout.addRow(option);
	layout.addRow(tr("Effectivity"), &effectivity_options);
	layout.addRow(tr("Text columns to translate"), &translated_columns);
	layout.addRow(&preview);
	layout.addRow(&error);
	QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
	if(extension)
	{
		auto *remove = buttons.addButton(tr("Remove language extension"), QDialogButtonBox::DestructiveRole);
		remove->setObjectName(QStringLiteral("mdm_remove_language_extension"));
		QObject::connect(remove, &QPushButton::clicked, &form, [&]() {
			const auto result = removeLanguageExtension(model, operations, extension);
			if(!result.isEmpty())
			{
				error.setText(result);
				return;
			}
			changed = true;
			form.accept();
		});
	}
	layout.addRow(&buttons);
	QObject::connect(&buttons, &QDialogButtonBox::rejected, &form, &QDialog::reject);
	QObject::connect(&name, &QLineEdit::textChanged, &form, update_preview);
	QObject::connect(&mnemonic, &QLineEdit::textChanged, &form, update_preview);
	const auto update_fields = [&]() {
		const auto selected = table_kind();
		const bool translation = translating();
		key_type.setText(primaryKeyType(selected));
		layout.setRowVisible(&name, !translation);
		layout.setRowVisible(&mnemonic, !translation);
		layout.setRowVisible(&path_label, !translation);
		layout.setRowVisible(&translated_table, translation);
		translated_table.setEnabled(standalone && !translation_target);
		layout.setRowVisible(&translated_columns, translation);
		if(ownership)
			layout.setRowVisible(&outside_path, !translation);
		if(standalone || reference || ownership)
			layout.setRowVisible(&path_choice, !translation && (standalone || reference || outside_path.isChecked()));
		if(physical_link)
		{
			layout.setRowVisible(&mandatory, !translation);
			layout.setRowVisible(&role, !translation);
		}
		layout.setRowVisible(&description, selected == TableKind::Dictionary);
		layout.setRowVisible(&enum_description, selected == TableKind::Enum);
		layout.setRowVisible(&ordinal, selected == TableKind::Dictionary);
		layout.setRowVisible(&active_flag, selected == TableKind::Dictionary);
		layout.setRowVisible(&business_changes, selected == TableKind::Business);
		layout.setRowVisible(&register_changes, selected == TableKind::Register);
		layout.setRowVisible(&effectivity_options, selected == TableKind::Business || selected == TableKind::Dictionary);
		QStringList columns;
		if(selected == TableKind::Dictionary)
			columns << QStringLiteral("name");
		else if(selected == TableKind::Enum)
			columns << QStringLiteral("label");
		else if(translation)
		{
			if(const auto owner = describe(translation_owner()))
				columns << owner->fullMnemonic() + QStringLiteral("__");
			columns << QStringLiteral("languageCode");
		}
		if(selected != TableKind::Enum && selected != TableKind::Namespace)
			columns << QStringLiteral("stdusr_created") << QStringLiteral("createdDati");
		if(selected == TableKind::Dictionary || translation)
			columns << QStringLiteral("stdusr_changed") << QStringLiteral("changedDati");
		layout.setRowVisible(&standard_columns, !columns.isEmpty());
		standard_columns.setText(columns.join(QStringLiteral(", ")));
		update_preview();
	};
	QObject::connect(&purpose, &QButtonGroup::idToggled, &form, [&](int, bool checked) {
		if(!checked)
			return;
		if(standalone || reference || ownership)
			populate_paths();
		update_fields();
	});
	QObject::connect(&schema_choice, &QComboBox::currentIndexChanged, &form, [&]() {
		populate_paths();
		populate_translation_owners();
		populate_translated_columns();
		update_fields();
	});
	QObject::connect(&translated_table, &QComboBox::currentIndexChanged, &form, [&]() {
		populate_translated_columns();
		update_fields();
	});
	QObject::connect(&path_choice, &QComboBox::currentIndexChanged, &form, update_preview);
	QObject::connect(&outside_path, &QCheckBox::toggled, &form, [&](bool checked) {
		layout.setRowVisible(&path_choice, reference || checked);
		update_fields();
	});
	update_fields();

	QObject::connect(&buttons, &QDialogButtonBox::accepted, &form, [&]() {
		try
		{
			require(!model->isProtected(), tr("The model is protected."));
			if(!standalone)
			{
				require(model->getTable(source_signature) == start, tr("The starting module is no longer available for editing."));
				require(starting_module.has_value(), tr("The starting table needs a primary key with an MDM mnemonic."));
				require(!membership || !isLanguageExtension(start), tr("Module membership needs two modules."));
			require(!isExternal(start) || (ownership && outside_path_selected),
					tr("External tables can only be targets of Reference and Ownership outside path."));
			}
			auto *schema = selected_schema();
			require(schema && !schema->isProtected(), tr("Choose an editable schema."));
			const auto selected = table_kind();
			if(translating())
			{
				auto *owner = translation_owner();
				const auto selected_columns = selected_translations();
				require(owner && owner->getSchema() == schema, tr("Choose a data-bearing module to translate."));
				if(extension)
				{
					require(extension == languageExtensionOf(owner), tr("The language extension is unavailable or protected."));
					changed = updateLanguageExtension(model, operations, owner, selected_columns, diagram_description.toPlainText());
				}
				else
				{
					createLanguageExtension(model, operations, owner, selected_columns, position, scene_index,
											diagram_description.toPlainText());
					changed = true;
				}
				form.accept();
				return;
			}
			ModuleCreation definition;
			definition.kind = selected;
			definition.name = name.text();
			definition.mnemonic = mnemonic.text();
			definition.path = current_path();
			definition.description = diagram_description.toPlainText();
			definition.role = role.text();
			definition.mandatory = mandatory.isChecked();
			definition.selected_root = (standalone || reference || outside_path.isChecked()) &&
									   path_choice.currentData(root_path_role).toBool();
			definition.no_overlap = no_overlap.isChecked();
			definition.origin = origin;
			if(definition.origin)
				definition.origin->outside_path = outside_path.isChecked();
			definition.fields = {selected == TableKind::Enum ? enum_description.isChecked() : description.isChecked(),
								 ordinal.isChecked(), active_flag.isChecked(),
								 selected == TableKind::Business ? business_changes.isChecked() : register_changes.isChecked()};
			for(const auto &[include, not_null] : effectivity_checkboxes)
			{
				if(include->isChecked())
					definition.fields.effectivity << include->text();
				if(not_null->isChecked())
					definition.fields.required_effectivity << include->text();
			}
			createModule(model, operations, schema, position, scene_index, definition);
			changed = true;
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
	if(translation_target)
		translated_columns.setFocus();
	else
		name.setFocus();
	return form.exec() == QDialog::Accepted && changed;
}
