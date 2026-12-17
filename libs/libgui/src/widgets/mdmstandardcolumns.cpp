/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#include "mdmstandardcolumns.h"
#include "databasemodel.h"
#include "index.h"
#include "mdmconstraintform.h"
#include "mdmconstraints.h"
#include "operationlist.h"
#include <QCheckBox>
#include <QCoreApplication>
#include <QSet>
#include <algorithm>
#include <memory>
#include <stdexcept>

namespace
{

QString tr(const char *text)
{
	return QCoreApplication::translate("MdmModuleForm", text);
}

QString effectivityUniqueName(const QString &mnemonic, const QString &column_name)
{
	return mnemonic + '_' + column_name + QStringLiteral("_au");
}

QString translatedUniqueName(Table *owner, const QString &column, const QString &mnemonic)
{
	if(owner && ((owner->getName().endsWith("_d") && column == "name") ||
				 (owner->getName().endsWith("_e") && column == "label")))
		return mnemonic + "_l_" + column + "_au";
	return {};
}

Column *addColumn(Table *table, const QString &name, PgSqlType type, bool not_null, BaseObject *collation = nullptr,
				  OperationList *operations = nullptr)
{
	auto column = std::make_unique<Column>();
	column->setName(name);
	column->setType(type);
	column->setNotNull(not_null);
	if(collation)
		column->setCollation(collation);
	table->addColumn(column.get());
	if(operations)
		operations->registerObject(column.get(), Operation::ObjCreated, -1, table);
	return column.release();
}

void addUnique(DatabaseModel *model, Table *table, const QString &name, std::initializer_list<Column *> columns,
			   OperationList *operations = nullptr)
{
	if(name.size() > BaseObject::ObjectNameMaxLength || name == table->getName() || Mdm::relationNameExists(model, table->getSchema(), name))
		throw std::runtime_error(tr("The generated index name %1 is invalid or already in use in the schema.").arg(name).toUtf8().constData());
	auto unique = std::make_unique<Constraint>();
	unique->setName(name);
	unique->setConstraintType(ConstraintType::Unique);
	for(auto *column : columns)
		unique->addColumn(column, Constraint::SourceCols);
	table->addConstraint(unique.get());
	if(operations)
		operations->registerObject(unique.get(), Operation::ObjCreated, -1, table);
	unique.release();
}

Table *auditUserTable(DatabaseModel *model, Table *table, Mdm::TableKind kind, const QString &mnemonic)
{
	const QString identity = QStringLiteral("stdusr");
	auto *user_table = mnemonic == identity && kind == Mdm::TableKind::Business ? table :
					   Mdm::findModule(model, table->getSchema(), identity);
	return Mdm::isNamespace(user_table) ? nullptr : user_table;
}

QString auditConstraintName(Mdm::TableKind kind, const QString &mnemonic, const QString &column)
{
	return kind == Mdm::TableKind::Translation ? Mdm::translationForeignKeyName(mnemonic, column) :
												Mdm::foreignKeyConstraintName(mnemonic, column);
}

void addAuditPair(DatabaseModel *model, Table *table, Mdm::TableKind kind, const QString &mnemonic, const QString &role,
				  bool mandatory, OperationList *operations = nullptr)
{
	auto *user_table = auditUserTable(model, table, kind, mnemonic);
	auto *user_key = user_table ? user_table->getPrimaryKey()->getColumn(0, Constraint::SourceCols) : nullptr;
	auto user_type = user_key ? user_key->getType() : PgSqlType(QStringLiteral("bigint"));
	if(user_type.isSerialType())
		user_type = user_type.getAliasType();

	const auto actor = QStringLiteral("stdusr_") + role;
	const auto timestamp = role + QStringLiteral("Dati");
	if(!table->getColumn(actor))
		addColumn(table, actor, user_type, mandatory, nullptr, operations);
	if(!table->getColumn(timestamp))
		addColumn(table, timestamp, PgSqlType::parseString(QStringLiteral("timestamp with time zone")), mandatory, nullptr, operations);
}

void addColumnGroup(DatabaseModel *model, Table *table, Mdm::TableKind kind, const QString &mnemonic,
					const Mdm::OptionalColumnGroup &group, OperationList *operations = nullptr,
					std::optional<bool> not_null = {})
{
	if(group.enabled == &Mdm::ColumnOptions::changes)
		addAuditPair(model, table, kind, mnemonic, QStringLiteral("changed"), false, operations);
	else if(const auto &name = group.names.front(); !table->getColumn(name))
	{
		auto *source = group.translated_from;
		auto type = source ? source->getType() : group.type.isEmpty() ?
					table->getPrimaryKey()->getColumn(0, Constraint::SourceCols)->getType() : PgSqlType::parseString(group.type);
		if(!source && type.isSerialType())
			type = type.getAliasType();
		const bool mandatory = !source && not_null.value_or(Mdm::isRequiredDictionaryColumn(kind, name));
		auto *column = addColumn(table, name, type, mandatory, source ? source->getCollation() : nullptr, operations);
		if(kind == Mdm::TableKind::Dictionary && name == "ordinal")
			addUnique(model, table, mnemonic + QStringLiteral("_ordinal_au"), {column}, operations);
		if(source)
			if(const auto unique = translatedUniqueName(dynamic_cast<Table *>(source->getParentTable()), name, mnemonic); !unique.isEmpty())
				addUnique(model, table, unique, {table->getColumn("languageCode"), column}, operations);
	}
}

}

QString Mdm::tableSuffix(TableKind kind)
{
	return QStringList {QString(), QStringLiteral("_d"), QStringLiteral("_e"), QStringLiteral("_r"),
						QStringLiteral("_l"), QStringLiteral("_m")}.at(static_cast<int>(kind));
}

QString Mdm::primaryKeyType(TableKind kind)
{
	if(kind == TableKind::Enum)
		return QStringLiteral("smallint");
	if(kind == TableKind::Dictionary || kind == TableKind::Namespace)
		return QStringLiteral("integer");
	return QStringLiteral("bigint");
}

std::optional<Mdm::TableKind> Mdm::standardColumnKind(Table *table)
{
	if(translationOwner(table))
		return TableKind::Translation;
	if(!describe(table) || isNamespace(table))
		return {};
	const auto name = table->getName();
	if(name.endsWith("_d"))
		return TableKind::Dictionary;
	if(name.endsWith("_e"))
		return TableKind::Enum;
	if(name.endsWith("_r"))
		return TableKind::Register;
	if(name.endsWith("_l"))
		return {};
	return TableKind::Business;
}

bool Mdm::isRequiredDictionaryColumn(std::optional<TableKind> kind, const QString &name)
{
	return kind == TableKind::Dictionary && (name == "ordinal" || name == "activeFlag");
}

bool Mdm::hasCustomAuditColumns(Table *table)
{
	const auto name = table->getName();
	return name == "stdDevice" || name == "std_device" || name == "stdusrSession" || name == "stdusr_session";
}

QString Mdm::effectivityColumnType(std::optional<TableKind> kind, const QString &name)
{
	if((kind != TableKind::Dictionary && kind != TableKind::Business) || !effectivityColumns().contains(name))
		return {};
	return name.endsWith("Dati") ? QStringLiteral("timestamptz") : QStringLiteral("date");
}

bool Mdm::mixesEffectivityTypes(const QStringList &names)
{
	return (names.contains("effectiveDate") || names.contains("expiryDate")) &&
			(names.contains("effectiveDati") || names.contains("expiryDati"));
}

bool Mdm::hasEffectivityPair(const QStringList &names)
{
	return !mixesEffectivityTypes(names) && ((names.contains("effectiveDate") && names.contains("expiryDate")) ||
			(names.contains("effectiveDati") && names.contains("expiryDati")));
}

void Mdm::configureEffectivityOptions(const std::vector<QCheckBox *> &columns, QCheckBox *unique, QCheckBox *no_overlap,
									 bool editable)
{
	const auto update = [columns, unique, no_overlap, editable]() {
		QStringList names;
		for(auto *column : columns)
			if(column->isChecked())
				names << column->text();
		for(auto *column : columns)
		{
			auto proposed = names;
			proposed << column->text();
			column->setEnabled(editable && (column->isChecked() || !mixesEffectivityTypes(proposed)));
		}
		const bool single_bound = names.size() == 1;
		unique->setText(single_bound ? tr("UNIQUE (%1)").arg(names.front()) : tr("UNIQUE"));
		unique->setChecked(single_bound);
		unique->setEnabled(false);
		no_overlap->setChecked(hasEffectivityPair(names));
		no_overlap->setEnabled(false);
	};
	for(auto *column : columns)
		QObject::connect(column, &QCheckBox::toggled, no_overlap, update);
	update();
}

Constraint *Mdm::standardEffectivityUnique(Table *table, const QString &column_name)
{
	if(effectivityColumnType(standardColumnKind(table), column_name).isEmpty())
		return nullptr;
	auto *column = table->getColumn(column_name);
	if(!column)
		return nullptr;
	auto *key = table->getConstraint(effectivityUniqueName(describe(table)->fullMnemonic(), column_name));
	return key && key->getConstraintType() == ConstraintType::Unique && key->getColumnCount(Constraint::SourceCols) == 1 &&
			key->getColumn(0, Constraint::SourceCols) == column ? key : nullptr;
}

bool Mdm::syncEffectivityConstraint(DatabaseModel *model, OperationList *operations, Table *table, bool create)
{
	auto *existing = standardEffectivityConstraint(table);
	if(!existing && !create)
		return false;
	auto *lower = table->getColumn("effectiveDate"), *upper = table->getColumn("expiryDate");
	const bool date = lower && upper;
	if(!date)
	{
		lower = table->getColumn("effectiveDati");
		upper = table->getColumn("expiryDati");
	}
	if(!lower || !upper)
		return false;
	const auto range = date ? QStringLiteral("daterange") : QStringLiteral("tstzrange");
	if(constraintRangeConstructor(lower->getType()) != range || constraintRangeConstructor(upper->getType()) != range)
		throw Exception(tr("The effectivity columns must have the standard data type."), ErrorCode::AsgInvalidTypeObject, PGM_FUNC, PGM_FILE, PGM_LINE);

	std::vector<Column *> keys;
	std::vector<Constraint *> foreign_keys;
	table->getForeignKeys(foreign_keys, true);
	const auto module = describe(table);
	auto *parent = module ? findModule(model, table->getSchema(), module->path) : nullptr;
	auto *owner = parent ? physicalTarget(model, parent) : nullptr;
	std::vector<Column *> owners;
	for(auto *key : foreign_keys)
		if(key->getReferencedTable() == owner)
			if(const auto link = describeForeignKey(key); link && link->kind == Kind::Ownership)
			{
				auto *column = key->getColumn(0, Constraint::SourceCols);
				if(link->role.isEmpty())
				{
					owners = {column};
					break;
				}
				owners.push_back(column);
			}
	if(owners.size() > 1)
		throw std::runtime_error(tr("Several ownership foreign keys match the main structural owner.").toStdString());
	if(owners.size() == 1 && owners.front()->isNotNull())
		keys.push_back(owners.front());
	auto draft = noOverlapDraft(model, effectivityConstraintName(table), keys, lower, upper, date);
	for(auto &element : draft.elements)
		if(!element.getOperator())
			throw Exception(tr("A PostgreSQL operator needed for effectivity No overlap is unavailable."), ErrorCode::AsgInvalidOperatorArguments, PGM_FUNC, PGM_FILE, PGM_LINE);
	if(!existing)
	{
		addConstraint(model, operations, table, ConstraintType::Exclude, draft);
		return true;
	}
	auto old_elements = existing->getExcludeElements();
	const auto same_element = [](ExcludeElement saved, ExcludeElement &expected) {
		// DBM omits the direction and NULL placement when sorting is disabled.
		if(!saved.isSortingEnabled() && !expected.isSortingEnabled())
		{
			saved.setSortingAttribute(Element::AscOrder, expected.getSortingAttribute(Element::AscOrder));
			saved.setSortingAttribute(Element::NullsFirst, expected.getSortingAttribute(Element::NullsFirst));
		}
		return saved == expected;
	};
	const bool needs_extension = draft.needs_btree_gist && !model->getExtension("btree_gist");
	if(!needs_extension && std::equal(old_elements.begin(), old_elements.end(), draft.elements.begin(), draft.elements.end(), same_element))
		return false;
	if(existing->isProtected() || existing->isAddedByRelationship())
		throw Exception(tr("The standard effectivity constraint is protected."), ErrorCode::RemProtectedObject, PGM_FUNC, PGM_FILE, PGM_LINE);
	if(needs_extension)
	{
		auto extension = std::make_unique<Extension>();
		extension->setName("btree_gist");
		auto *schema = model->getSchema("public");
		extension->setSchema(schema ? schema : table->getSchema());
		model->addExtension(extension.get());
		if(operations)
			operations->registerObject(extension.get(), Operation::ObjCreated);
		extension.release();
	}
	if(operations)
		operations->registerObject(existing, Operation::ObjModified, -1, table);
	existing->addExcludeElements(draft.elements);
	existing->updateDependencies();
	table->resetHashCode();
	return true;
}

bool Mdm::removeStandardConstraintForColumn(OperationList *operations, Column *column)
{
	auto *table = dynamic_cast<Table *>(column->getParentTable());
	if(!table || table->isPartitionKeyRefColumn(column))
		return false;
	const auto name = column->getName();
	Constraint *key = nullptr;
	if(name == "ordinal")
		key = standardDictionaryUnique(table, name);
	else if(effectivityColumns().contains(name))
	{
		key = standardEffectivityUnique(table, name);
		if(auto *effectivity = key ? nullptr : standardEffectivityConstraint(table))
			for(const auto &entry : diagramConstraints(table))
				if(entry.constraint == effectivity && entry.columns.contains(column))
					key = effectivity;
	}
	if(!key)
		return false;
	if(key->isProtected() || key->isAddedByRelationship())
		throw Exception(tr("The standard constraint %1 is protected.").arg(key->getName()), ErrorCode::RemProtectedObject, PGM_FUNC, PGM_FILE, PGM_LINE);
	const auto references = column->getReferences();
	if(!std::all_of(references.cbegin(), references.cend(), [key](auto *ref) { return ref == key; }))
		return false;
	operations->registerObject(key, Operation::ObjRemoved, -1, table);
	table->removeObject(key);
	return true;
}

std::vector<Mdm::OptionalColumnGroup> Mdm::optionalColumnGroups(TableKind kind, Table *translation_owner)
{
	std::vector<OptionalColumnGroup> groups;
	switch(kind)
	{
		case TableKind::Dictionary:
			groups = {{{"description"}, "varchar(2000)", &ColumnOptions::description},
					{{"ordinal"}, {}, &ColumnOptions::ordinal},
					{{"activeFlag"}, "boolean", &ColumnOptions::active_flag}};
			break;
		case TableKind::Enum:
			return {{{"description"}, "text", &ColumnOptions::description}};
		case TableKind::Business:
			groups = {{{"stdusr_changed", "changedDati"}, {}, &ColumnOptions::changes}};
			break;
		case TableKind::Register:
			return {{{"stdusr_changed", "changedDati"}, {}, &ColumnOptions::changes}};
		case TableKind::Translation:
		{
			if(translation_owner)
			{
				for(auto *object : *translation_owner->getObjectList(ObjectType::Column))
				{
					auto *column = static_cast<Column *>(object);
					if(isTranslatableColumn(translation_owner, column))
						groups.push_back({{column->getName()}, {}, nullptr, column});
				}
			}
			return groups;
		}
		case TableKind::Namespace:
			return {};
	}
	for(const auto &name : effectivityColumns())
	{
		const auto type = effectivityColumnType(kind, name);
		if(!type.isEmpty())
			groups.push_back({{name}, type, nullptr, nullptr, true});
	}
	return groups;
}

QString Mdm::updateOptionalColumns(DatabaseModel *model, OperationList *operations, Table *table, TableKind kind,
								  const std::vector<OptionalColumnChange> &changes, bool validate_only, std::optional<bool> effectivity_constraint)
{
	if(changes.empty() && !effectivity_constraint)
		return {};
	if(model->isProtected() || table->isProtected() || table->getSchema()->isProtected())
		return tr("The module or schema is protected.");

	auto *owner = kind == TableKind::Translation ? translationOwner(table) : nullptr;
	const auto module = describe(owner ? owner : table);
	if(!module || (kind == TableKind::Translation && !owner))
		return tr("The module's standard columns cannot be determined.");
	const auto mnemonic = module->fullMnemonic();
	QSet<TableObject *> removed_keys, removed_indexes;
	std::vector<Column *> removed_columns;
	QStringList period_columns;
	for(const auto &name : effectivityColumns())
		if(table->getColumn(name))
			period_columns << name;
	const auto original_period = period_columns;
	for(const auto &[group, enabled, not_null] : changes)
		if(group.effectivity)
		{
			period_columns.removeAll(group.names.front());
			if(enabled)
				period_columns << group.names.front();
		}
	if((period_columns != original_period || effectivity_constraint) && mixesEffectivityTypes(period_columns))
		return tr("Choose Date or Dati effectivity columns for this module.");
	auto *current_effectivity = standardEffectivityConstraint(table);
	const bool use_effectivity = hasEffectivityPair(period_columns);
	const QString single_bound = period_columns.size() == 1 ? period_columns.front() : QString();
	auto *current_unique = standardEffectivityUnique(table, single_bound);
	const bool use_unique = !effectivityColumnType(kind, single_bound).isEmpty();
	if(effectivity_constraint || period_columns != original_period)
	{
		for(const auto &name : original_period)
			if(auto *key = standardEffectivityUnique(table, name); key && (key != current_unique || !use_unique))
			{
				if(key->isProtected() || key->isAddedByRelationship())
					return tr("The standard effectivity constraint is protected.");
				removed_keys.insert(key);
			}
	}
	const auto unique_name = use_unique && !current_unique ? effectivityUniqueName(mnemonic, single_bound) : QString();
	if(!unique_name.isEmpty() && (unique_name.size() > BaseObject::ObjectNameMaxLength || unique_name == table->getName() ||
			table->getConstraint(unique_name) || relationNameExists(model, table->getSchema(), unique_name)))
		return tr("The generated index name %1 is invalid or already in use in the schema.").arg(unique_name);
	const bool replaces_bounds = std::any_of(original_period.cbegin(), original_period.cend(), [&](const QString &name) {
		return !period_columns.contains(name);
	});
	if(current_effectivity && (!use_effectivity || replaces_bounds))
	{
		if(current_effectivity->isProtected() || current_effectivity->isAddedByRelationship())
			return tr("The standard effectivity constraint is protected.");
		removed_keys.insert(current_effectivity);
	}
	if(use_effectivity && !current_effectivity)
	{
		const auto name = effectivityConstraintName(table);
		if(name.size() > BaseObject::ObjectNameMaxLength || table->getConstraint(name) || relationNameExists(model, table->getSchema(), name))
			return tr("The generated index name %1 is invalid or already in use in the schema.").arg(name);
	}
	for(const auto &[group, enabled, not_null] : changes)
	{
		const bool audit = group.enabled == &ColumnOptions::changes;
		if(enabled)
		{
			if(kind == TableKind::Dictionary && group.enabled == &ColumnOptions::ordinal && !table->getColumn("ordinal"))
			{
				const auto name = mnemonic + QStringLiteral("_ordinal_au");
				if(name.size() > BaseObject::ObjectNameMaxLength || table->getConstraint(name) || relationNameExists(model, table->getSchema(), name))
					return tr("The generated index name %1 is invalid or already in use in the schema.").arg(name);
			}
			const auto required = group.translated_from ? std::optional<bool>{false} : group.effectivity ? not_null : std::nullopt;
			if(required)
			{
				auto *column = table->getColumn(group.names.front());
				if(column && column->isNotNull() != *required &&
						(column->isProtected() || column->isAddedByRelationship() ||
						 (!*required && (column->isIdentity() ||
											 table->isConstraintRefColumn(column, ConstraintType::PrimaryKey)))))
					return tr("Column %1 cannot change its nullability.").arg(column->getName());
			}
			if(group.translated_from && (!owner || owner->getColumn(group.names.front()) != group.translated_from ||
										!isTranslatableColumn(owner, group.translated_from)))
				return tr("The selected column %1 is no longer available for translation.").arg(group.names.front());
			if(const auto unique = translatedUniqueName(owner, group.names.front(), mnemonic); !unique.isEmpty() &&
				!table->getColumn(group.names.front()) && relationNameExists(model, table->getSchema(), unique))
				return tr("The generated index name %1 is invalid or already in use in the schema.").arg(unique);
			continue;
		}

		for(const auto &name : group.names)
		{
			auto *column = table->getColumn(name);
			if(!column)
				continue;
			if(column->isProtected() || column->isAddedByRelationship() || table->isPartitionKeyRefColumn(column))
				return tr("Column %1 is protected or used by a partition key.").arg(name);
			if(name == "ordinal")
				if(auto *key = standardDictionaryUnique(table, name); key && !key->isProtected() && !key->isAddedByRelationship())
					removed_keys.insert(key);
			if(const auto unique = translatedUniqueName(owner, name, mnemonic); !unique.isEmpty())
				if(auto *key = table->getConstraint(unique); key && key->getConstraintType() == ConstraintType::Unique &&
						key->getColumnCount(Constraint::SourceCols) == 2 &&
						key->getColumn(0, Constraint::SourceCols) == table->getColumn("languageCode") &&
						key->getColumn(1, Constraint::SourceCols) == column)
					removed_keys.insert(key);
			if(audit && name == group.names.front())
			{
				auto *fk = table->getConstraint(auditConstraintName(kind, mnemonic, name));
				auto *user = fk ? dynamic_cast<Table *>(fk->getReferencedTable()) : nullptr;
				const auto identity = describe(user);
				if(fk && fk->getConstraintType() == ConstraintType::ForeignKey && identity &&
						identity->fullMnemonic() == "stdusr" && fk->getColumnCount(Constraint::SourceCols) == 1 &&
						fk->getColumn(0, Constraint::SourceCols) == column)
				{
					removed_keys.insert(fk);
					if(auto *index = foreignKeyIndex(table, fk))
						removed_indexes.insert(index);
				}
			}
			for(auto *reference : column->getReferences())
			{
				auto *related = dynamic_cast<TableObject *>(reference);
				if(!related || (!removed_keys.contains(related) && !removed_indexes.contains(related)) ||
						related->isProtected() || related->isAddedByRelationship())
					return tr("Column %1 is used by %2. Remove that dependency first.").arg(name, reference->getName());
			}
			removed_columns.push_back(column);
		}
	}

	if(validate_only)
		return {};
	const int initial_operation = operations->getCurrentIndex();
	const auto remove = [&](auto *child) {
		operations->registerObject(child, Operation::ObjRemoved, -1, table);
		table->removeObject(child);
	};
	try
	{
		for(auto *index : removed_indexes)
			remove(index);
		for(auto *fk : removed_keys)
			remove(fk);
		for(auto *column : removed_columns)
			remove(column);
		for(const auto &[group, enabled, not_null] : changes)
			if(enabled)
			{
				const auto &name = group.names.front();
				const auto required = group.translated_from ? std::optional<bool>{false} : group.effectivity ? not_null : std::nullopt;
				auto *column = required ? table->getColumn(name) : nullptr;
				if(!column)
					addColumnGroup(model, table, kind, mnemonic, group, operations, not_null);
				else if(column->isNotNull() != *required)
				{
					operations->registerObject(column, Operation::ObjModified, -1, table);
					column->setNotNull(*required);
					table->resetHashCode();
				}
			}
		if(use_effectivity)
			syncEffectivityConstraint(model, operations, table, true);
		if(!unique_name.isEmpty())
			addUnique(model, table, unique_name, {table->getColumn(single_bound)}, operations);
		return {};
	}
	catch(...)
	{
		operations->ignoreOperationChain(true);
		while(operations->getCurrentIndex() > initial_operation)
		{
			operations->undoOperation();
			operations->removeLastOperation();
		}
		operations->ignoreOperationChain(false);
		throw;
	}
}

bool Mdm::isTranslatableColumn(Table *owner, Column *column)
{
	if(!owner || !column || column->isGenerated() || column->getName() == QStringLiteral("languageCode"))
		return false;
	auto type = column->getType();
	return Mdm::isTextCheckType(type) &&
			!owner->isConstraintRefColumn(column, ConstraintType::PrimaryKey) &&
			!owner->isConstraintRefColumn(column, ConstraintType::ForeignKey);
}

Column *Mdm::translatedMainColumn(Table *extension, const QString &name)
{
	auto *owner = translationOwner(extension);
	auto *column = owner ? owner->getColumn(name) : nullptr;
	return isTranslatableColumn(owner, column) ? column : nullptr;
}

std::unique_ptr<Table> Mdm::makeDefaultRoot(DatabaseModel *model, BaseObject *schema, const QString &name,
										   const QString &mnemonic)
{
	auto root = std::make_unique<Table>();
	root->setSchema(schema);
	root->setName(name + tableSuffix(TableKind::Namespace));
	markDefaultRoot(root.get());
	root->setCollapseMode(BaseTable::AllAttribsCollapsed);
	auto key = std::make_unique<Column>();
	key->setName(mnemonic + '_');
	key->setType(PgSqlType(primaryKeyType(TableKind::Namespace)));
	key->setNotNull(true);
	auto primary = std::make_unique<Constraint>();
	primary->setName(key->getName());
	primary->setConstraintType(ConstraintType::PrimaryKey);
	primary->addColumn(key.get(), Constraint::SourceCols);
	root->addColumn(key.get(), 0);
	key.release();
	root->addConstraint(primary.get());
	primary.release();
	addStandardColumns(model, root.get(), TableKind::Namespace, mnemonic, {}, nullptr, {});
	return root;
}

std::unique_ptr<Table> Mdm::makeRootMirror(DatabaseModel *model, BaseObject *schema, Table *root)
{
	const auto mnemonic = describe(root)->mnemonic;
	if(defaultRoot(model, schema, mnemonic))
		return {};
	bool ambiguous = false;
	const auto *existing = findModule(model, schema, mnemonic, &ambiguous);
	if(existing || ambiguous)
		throw std::runtime_error(tr("The root mnemonic %1 is in use in this schema.").arg(mnemonic).toUtf8().constData());
	const auto name = root->getName().chopped(2);
	if(findModuleByName(model, schema, {}, name))
		throw std::runtime_error(tr("This module name is already in use in this namespace.").toUtf8().constData());
	if(relationNameExists(model, schema, root->getName()) || relationNameExists(model, schema, mnemonic + '_'))
		throw std::runtime_error(tr("The root table or key name is already in use in this schema.").toUtf8().constData());
	return makeDefaultRoot(model, schema, name, mnemonic);
}

void Mdm::addStandardColumns(DatabaseModel *model, Table *table, TableKind kind, const QString &mnemonic,
							const ColumnOptions &options, Table *translation_owner, const QStringList &translated_columns)
{
	if(kind == TableKind::Namespace)
	{
		auto empty = std::make_unique<Constraint>();
		empty->setName(QStringLiteral("empty_ac"));
		empty->setConstraintType(ConstraintType::Check);
		empty->setExpression(QStringLiteral("false"));
		table->addConstraint(empty.get());
		empty.release();
		return;
	}

	if(kind == TableKind::Translation)
	{
		auto *target_key = translation_owner->getPrimaryKey()->getColumn(0, Constraint::SourceCols);
		auto owner_type = target_key->getType();
		if(owner_type.isSerialType())
			owner_type = owner_type.getAliasType();
		auto *owner_key = addColumn(table, mnemonic + QStringLiteral("__"), owner_type, true);
		auto language_type = PgSqlType(QStringLiteral("varchar"));
		language_type.setLength(35);
		auto *language = addColumn(table, QStringLiteral("languageCode"), language_type, true);
		addUnique(model, table, mnemonic + QStringLiteral("_l_language_au"), {owner_key, language});
		addTranslationOwnerKey(model, table, translation_owner, owner_key);
		for(const auto &name : translated_columns)
		{
			auto *source = translation_owner->getColumn(name);
			if(!isTranslatableColumn(translation_owner, source))
				throw std::runtime_error(tr("The selected column %1 is no longer available for translation.").arg(name).toUtf8().constData());
			auto *translated = addColumn(table, source->getName(), source->getType(), false, source->getCollation());
			if(const auto unique = translatedUniqueName(translation_owner, name, mnemonic); !unique.isEmpty())
				addUnique(model, table, unique, {language, translated});
		}
	}
	if(kind == TableKind::Dictionary)
	{
		auto *name = addColumn(table, QStringLiteral("name"), PgSqlType::parseString(QStringLiteral("varchar(120)")), true);
		addUnique(model, table, mnemonic + QStringLiteral("_name_au"), {name});
	}
	if(kind == TableKind::Enum)
	{
		auto *code = addColumn(table, QStringLiteral("code"), PgSqlType(QStringLiteral("text")), true);
		auto *label = addColumn(table, QStringLiteral("label"), PgSqlType::parseString(QStringLiteral("varchar(60)")), true);
		addUnique(model, table, mnemonic + QStringLiteral("_code_au"), {code});
		addUnique(model, table, mnemonic + QStringLiteral("_label_au"), {label});
	}
	if(kind == TableKind::Business || kind == TableKind::Register)
		addAuditPair(model, table, kind, mnemonic, QStringLiteral("created"), true);
	for(const auto &group : optionalColumnGroups(kind))
		if(group.effectivity && options.effectivity.contains(group.names.front()))
			addColumnGroup(model, table, kind, mnemonic, group, nullptr, options.required_effectivity.contains(group.names.front()));
		else if(group.enabled && options.*group.enabled)
			addColumnGroup(model, table, kind, mnemonic, group);
	if(options.effectivity.size() == 1)
		if(auto *column = table->getColumn(options.effectivity.front()))
			addUnique(model, table, effectivityUniqueName(mnemonic, column->getName()), {column});
	if(kind == TableKind::Dictionary || kind == TableKind::Translation)
	{
		addAuditPair(model, table, kind, mnemonic, QStringLiteral("created"), true);
		addAuditPair(model, table, kind, mnemonic, QStringLiteral("changed"), false);
	}
}
