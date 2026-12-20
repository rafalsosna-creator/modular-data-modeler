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
#include <QRegularExpression>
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

[[noreturn]] void rejectEffectivity(const QString &message)
{
	throw Exception(message, ErrorCode::AsgInvalidTypeObject, PGM_FUNC, PGM_FILE, PGM_LINE);
}

void addUnique(DatabaseModel *model, Table *table, const QString &name, const std::vector<Column *> &columns,
			   OperationList *operations = nullptr, bool nulls_not_distinct = false)
{
	if(name.size() > BaseObject::ObjectNameMaxLength || name == table->getName() || Mdm::relationNameExists(model, table->getSchema(), name))
		throw std::runtime_error(tr("The generated index name %1 is invalid or already in use in the schema.").arg(name).toUtf8().constData());
	auto unique = std::make_unique<Constraint>();
	unique->setName(name);
	unique->setConstraintType(ConstraintType::Unique);
	unique->setNullsNotDistinct(nulls_not_distinct);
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

QStringList Mdm::effectivityBounds(Table *table)
{
	QStringList names;
	for(const auto &name : effectivityColumns())
		if(table->getColumn(name))
			names << name;
	return names;
}

bool Mdm::hasEffectivityPair(const QStringList &names)
{
	return names.size() == 2 && ((names.contains("effectiveDate") && names.contains("expiryDate")) ||
			(names.contains("effectiveDati") && names.contains("expiryDati")));
}

static bool hasContinuousPair(const QStringList &names)
{
	return names.size() == 2 && ((names.contains("effectiveDate") && names.contains("lastExpiryDate")) ||
			(names.contains("effectiveDati") && names.contains("lastExpiryDati")));
}

bool Mdm::invalidEffectivityBounds(const QStringList &names)
{
	return names.size() == 1 ? names.front().startsWith("lastExpiry") :
		   !names.isEmpty() && !hasEffectivityPair(names) && !hasContinuousPair(names);
}

static QString uniqueEffectivityBound(const QStringList &names)
{
	if(hasContinuousPair(names))
		return names.contains("effectiveDate") ? QStringLiteral("effectiveDate") : QStringLiteral("effectiveDati");
	return names.size() == 1 && !Mdm::invalidEffectivityBounds(names) ? names.front() : QString();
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
			column->setEnabled(editable && (column->isChecked() || !invalidEffectivityBounds(proposed)));
		}
		const auto bound = uniqueEffectivityBound(names);
		unique->setText(bound.isEmpty() ? tr("UNIQUE") : tr("UNIQUE NULLS NOT DISTINCT (%1)").arg(bound));
		unique->setChecked(!bound.isEmpty());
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
	const auto id = describe(table)->fullMnemonic();
	auto *key = table->getConstraint(effectivityUniqueName(id, column_name));
	if(!key)
		key = table->getConstraint(id + '_' + column_name + "_u");
	if(!key || key->getConstraintType() != ConstraintType::Unique || key->isDeferrable() || key->isSQLDisabled())
		return nullptr;
	const auto columns = key->getColumns(Constraint::SourceCols);
	return !columns.empty() && columns.back() == column &&
		   (columns.size() == 1 || (columns.size() == 2 && columns.front()->getName().contains("__"))) ? key : nullptr;
}

static Column *effectivityOwner(DatabaseModel *model, Table *table)
{
	std::vector<Constraint *> foreign_keys;
	table->getForeignKeys(foreign_keys, true);
	const auto module = Mdm::describe(table);
	auto *parent = module ? Mdm::findModule(model, table->getSchema(), module->path) : nullptr;
	auto *owner = parent ? Mdm::physicalTarget(model, parent) : nullptr;
	std::vector<Column *> owners;
	for(auto *key : foreign_keys)
		if(key->getReferencedTable() == owner)
			if(const auto link = Mdm::describeForeignKey(key); link && link->kind == Mdm::Kind::Ownership)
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
		rejectEffectivity(tr("Several ownership foreign keys match the main structural owner."));
	return owners.size() == 1 && owners.front()->isNotNull() ? owners.front() : nullptr;

}

static bool syncEffectivityExclusion(DatabaseModel *model, OperationList *operations, Table *table,
									 Constraint *existing, const QStringList &bounds)
{
	using namespace Mdm;
	const bool date = bounds.contains("effectiveDate");
	auto *lower = table->getColumn(date ? "effectiveDate" : "effectiveDati");
	auto *upper = table->getColumn(date ? "expiryDate" : "expiryDati");
	std::vector<Column *> keys;
	if(auto *owner = effectivityOwner(model, table))
		keys.push_back(owner);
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

static QString effectivityOrderExpression(const QString &lower, const QString &upper)
{
	return QStringLiteral("(\"%1\" IS NULL OR \"%2\" IS NULL OR \"%1\" %3 \"%2\")")
		.arg(lower, upper, lower.endsWith("Date") ? "<=" : "<");
}

static Constraint *effectivityOrderCheck(Table *table)
{
	const auto id = Mdm::describe(table)->fullMnemonic();
	const auto normalize = [](QString expression) {
		return expression.remove(QRegularExpression(QStringLiteral("[\\s()\\\"]")));
	};
	for(const auto &name : QStringList{"effectivity_ac", id + "_effectivity_ac", id + "_effectivity_c"})
		if(auto *check = table->getConstraint(name); check && check->getConstraintType() == ConstraintType::Check &&
		   !check->isSQLDisabled())
			for(const auto &suffix : QStringList{"Date", "Dati"})
				for(const auto &end : QStringList{"expiry", "lastExpiry"})
					if(normalize(check->getExpression()) == normalize(effectivityOrderExpression("effective" + suffix, end + suffix)))
						return check;
	return nullptr;
}

static void checkEffectivityEditable(Constraint *constraint)
{
	if(constraint->isProtected() || constraint->isAddedByRelationship())
		rejectEffectivity(tr("The standard effectivity constraint is protected."));
}

static void removeEffectivityConstraint(OperationList *operations, Table *table, Constraint *constraint)
{
	checkEffectivityEditable(constraint);
	if(operations)
		operations->registerObject(constraint, Operation::ObjRemoved, -1, table);
	table->removeObject(constraint);
	if(!operations)
		delete constraint;
}

bool Mdm::syncEffectivityConstraint(DatabaseModel *model, OperationList *operations, Table *table, bool create)
{
	const auto kind = standardColumnKind(table);
	if(kind != TableKind::Dictionary && kind != TableKind::Business)
		return false;
	const auto bounds = effectivityBounds(table);
	auto *exclusion = standardEffectivityConstraint(table);
	auto *check = effectivityOrderCheck(table);
	const auto unique_bound = uniqueEffectivityBound(bounds);
	auto *unique = standardEffectivityUnique(table, unique_bound);
	if(!create && !exclusion && !check && !unique)
		return false;
	if(invalidEffectivityBounds(bounds))
		rejectEffectivity(tr("Choose a single effectivity bound or one supported Date or Dati pair."));
	for(const auto &name : bounds)
		if(constraintRangeConstructor(table->getColumn(name)->getType()) !=
				(name.endsWith("Date") ? "daterange" : "tstzrange"))
			rejectEffectivity(tr("The effectivity columns must have the standard data type."));

	auto *owner = bounds.size() == 2 ? effectivityOwner(model, table) : nullptr;
	const auto id = describe(table)->fullMnemonic();
	const auto unique_name = effectivityUniqueName(id, unique_bound);
	const auto exclude_name = effectivityConstraintName(table);
	const auto order_name = QStringLiteral("effectivity_ac");
	const auto requireAvailable = [&](const QString &name, const Constraint *managed, bool index_name) {
		if(auto *occupant = table->getConstraint(name); occupant && occupant != managed)
			rejectEffectivity(tr("The standard effectivity constraint %1 has an unexpected definition.").arg(name));
		if(index_name && !table->getConstraint(name) && relationNameExists(model, table->getSchema(), name))
			rejectEffectivity(tr("The generated index name %1 is invalid or already in use in the schema.").arg(name));
	};
	if(!unique_bound.isEmpty())
		requireAvailable(unique_name, unique, true);
	if(bounds.size() == 2)
		requireAvailable(order_name, check, false);
	if(hasEffectivityPair(bounds))
		requireAvailable(exclude_name, exclusion, true);

	bool changed = false;
	const auto modify = [&](Constraint *constraint) {
		checkEffectivityEditable(constraint);
		if(operations)
			operations->registerObject(constraint, Operation::ObjModified, -1, table);
		changed = true;
	};
	for(const auto &name : bounds)
		if(auto *old = standardEffectivityUnique(table, name); old && old != unique)
		{
			removeEffectivityConstraint(operations, table, old);
			changed = true;
		}

	if(!unique_bound.isEmpty())
	{
		std::vector<Column *> keys;
		if(owner)
			keys.push_back(owner);
		keys.push_back(table->getColumn(unique_bound));
		if(!unique)
		{
			addUnique(model, table, unique_name, keys, operations, true);
			changed = true;
		}
		else if(unique->getName() != unique_name || !unique->isNullsNotDistinct() ||
				unique->getColumns(Constraint::SourceCols) != keys)
		{
			modify(unique);
			unique->setName(unique_name);
			unique->removeColumns();
			unique->addColumns(keys, Constraint::SourceCols);
			unique->setNullsNotDistinct(true);
			unique->updateDependencies();
		}
	}

	if(hasEffectivityPair(bounds))
	{
		if(exclusion && exclusion->getName() != exclude_name)
		{
			modify(exclusion);
			exclusion->setName(exclude_name);
			table->resetHashCode();
		}
		changed |= syncEffectivityExclusion(model, operations, table, exclusion, bounds);
	}
	else if(exclusion)
	{
		removeEffectivityConstraint(operations, table, exclusion);
		changed = true;
	}

	if(bounds.size() == 2)
	{
		const auto lower = bounds.contains("effectiveDate") ? QStringLiteral("effectiveDate") : QStringLiteral("effectiveDati");
		const auto upper = bounds.front() == lower ? bounds.back() : bounds.front();
		const auto expression = effectivityOrderExpression(lower, upper);
		if(!check)
		{
			auto constraint = std::make_unique<Constraint>();
			constraint->setName(order_name);
			constraint->setConstraintType(ConstraintType::Check);
			constraint->setExpression(expression);
			table->addConstraint(constraint.get());
			if(operations)
				operations->registerObject(constraint.get(), Operation::ObjCreated, -1, table);
			constraint.release();
			changed = true;
		}
		else if(check->getName() != order_name || check->getExpression() != expression)
		{
			modify(check);
			check->setName(order_name);
			check->setExpression(expression);
			check->updateDependencies();
		}
	}
	else if(check)
	{
		removeEffectivityConstraint(operations, table, check);
		changed = true;
	}
	if(changed)
		table->resetHashCode();
	return changed;
}

bool Mdm::removeStandardConstraintForColumn(OperationList *operations, Column *column)
{
	auto *table = dynamic_cast<Table *>(column->getParentTable());
	if(!table || table->isPartitionKeyRefColumn(column))
		return false;
	const auto name = column->getName();
	QSet<Constraint *> managed;
	if(name == "ordinal")
	{
		if(auto *key = standardDictionaryUnique(table, name))
			managed.insert(key);
	}
	else if(!effectivityColumnType(standardColumnKind(table), name).isEmpty())
	{
		auto remaining = effectivityBounds(table);
		remaining.removeAll(name);
		if(invalidEffectivityBounds(remaining))
			throw Exception(tr("Choose a single effectivity bound or one supported Date or Dati pair."),
							ErrorCode::AsgInvalidTypeObject, PGM_FUNC, PGM_FILE, PGM_LINE);
		for(const auto &bound : effectivityBounds(table))
			if(auto *key = standardEffectivityUnique(table, bound); key && key->isColumnReferenced(column))
				managed.insert(key);
		const auto *exclusion = standardEffectivityConstraint(table);
		const auto *check = effectivityOrderCheck(table);
		for(const auto &entry : diagramConstraints(table))
			if((entry.constraint == exclusion || entry.constraint == check) && entry.columns.contains(column))
				managed.insert(entry.constraint);
	}
	if(managed.isEmpty())
		return false;
	const auto references = column->getReferences();
	if(!std::all_of(references.cbegin(), references.cend(), [&](auto *ref) {
		return managed.contains(dynamic_cast<Constraint *>(ref));
	}))
		return false;
	for(auto *key : managed)
		removeEffectivityConstraint(operations, table, key);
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
	period_columns.sort();
	const auto original_period = period_columns;
	for(const auto &[group, enabled, not_null] : changes)
		if(group.effectivity)
		{
			period_columns.removeAll(group.names.front());
			if(enabled)
				period_columns << group.names.front();
		}
	period_columns.sort();
	if(invalidEffectivityBounds(period_columns))
		return tr("Choose a single effectivity bound or one supported Date or Dati pair.");
	if(period_columns != original_period)
	{
		const auto collect = [&](Constraint *constraint) {
			if(constraint)
				removed_keys.insert(constraint);
		};
		for(const auto &name : original_period)
			collect(standardEffectivityUnique(table, name));
		collect(standardEffectivityConstraint(table));
		collect(effectivityOrderCheck(table));
		for(auto *key : removed_keys)
			if(key->isProtected() || key->isAddedByRelationship())
				return tr("The standard effectivity constraint is protected.");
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
		if(effectivity_constraint || period_columns != original_period)
			syncEffectivityConstraint(model, operations, table, true);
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
	if(kind == TableKind::Dictionary || kind == TableKind::Translation)
	{
		addAuditPair(model, table, kind, mnemonic, QStringLiteral("created"), true);
		addAuditPair(model, table, kind, mnemonic, QStringLiteral("changed"), false);
	}
}
