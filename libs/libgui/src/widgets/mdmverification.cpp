/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#include "mdmverification.h"
#include "databasemodel.h"
#include "mdmconstraints.h"
#include "operationlist.h"
#include "mdmstandardcolumns.h"
#include <algorithm>
#include <QCoreApplication>
#include <QRegularExpression>
#include <functional>
#include <memory>
#include <optional>

namespace
{
QString tr(const char *text)
{
	return QCoreApplication::translate("MdmVerification", text);
}

using Columns = std::vector<Column *>;
using Target = std::pair<Table *, Column *>;

struct Module
{
	Table *table;
	Column *key;
	QString id;
	bool translation;
};

bool canEdit(BaseObject *object)
{
	return !object->isProtected() && !object->isSystemObject();
}

QString keyType(Table *table)
{
	const QString name = table->getName();
	if(name.endsWith("_m") || name.endsWith("_d"))
		return Mdm::primaryKeyType(Mdm::TableKind::Dictionary);
	return Mdm::primaryKeyType(name.endsWith("_e") ? Mdm::TableKind::Enum : Mdm::TableKind::Business);
}

PgSqlType referenceType(Column *key)
{
	auto type = key->getType();
	return type.isSerialType() ? type.getAliasType() : type;
}

class Verifier
{
	DatabaseModel *model;
	OperationList *operations;
	Mdm::Verification result;
	std::vector<Module> modules;
	QHash<QString, QList<Target>> targets_by_id;
	QSet<Table *> updated, refresh_foreign_keys;
	bool primary_key_added = false;

	void verifyDomains()
	{
		auto *schema = model->getSchema("public");
		if(!schema)
			return;
		const auto normalize = [](QString expression) {
			static const QRegularExpression decoration(R"sql([\s()"]|\bpublic\.|::text)sql");
			return expression.remove(decoration);
		};
		for(const auto &spec : Mdm::standardDomains())
		{
			const auto name = QStringLiteral("public.") + BaseObject::formatName(spec.name);
			const auto fail = [&](const QString &message) { result.problems.append(name + " — " + message); };
			const auto record = [&](const QString &message) { result.repairs.append(name + " — " + message); };
			auto *type = model->getObject(name, ObjectType::Domain);
			auto *domain = dynamic_cast<Domain *>(type);
			const auto base = PgSqlType::parseString(spec.type);
			if(!domain && (model->getObject(name, ObjectType::Type) || model->getObject(name, ObjectType::Table) ||
						  model->getObject(name, ObjectType::View)))
			{
				fail(tr("The standard domain name is already in use."));
				continue;
			}
			try
			{
				if(!domain)
				{
					if(!canEdit(model))
						continue;
					auto added = std::make_unique<Domain>();
					added->setSchema(schema);
					added->setName(spec.name);
					added->setType(base);
					if(!spec.check.isEmpty())
						added->addCheckConstraint(spec.check, spec.expression);
					added->setSQLDisabled(true);
					model->addDomain(added.get());
					added.release();
					record(tr("Added a standard domain."));
					continue;
				}
				if(!domain->getType().isExactTo(base) || domain->getCollation() || domain->isNotNull() ||
				   !domain->getDefaultValue().isEmpty())
				{
					fail(tr("The standard domain has a different base type, collation, optionality or default."));
					continue;
				}
				const auto checks = domain->getCheckConstraints();
				const auto expected = checks.find(spec.check);
				if(checks.size() > (spec.check.isEmpty() ? 0u : (expected == checks.end() ? 0u : 1u)) ||
				   (expected != checks.end() && normalize(expected->second) != normalize(spec.expression)))
				{
					fail(tr("The standard domain has a different CHECK definition."));
					continue;
				}
				const bool missing = !spec.check.isEmpty() && expected == checks.end();
				if((missing || !domain->isSQLDisabled()) && canEdit(model) && canEdit(domain))
				{
					if(missing)
						domain->addCheckConstraint(spec.check, spec.expression);
					domain->setSQLDisabled(true);
					record(missing ? tr("Added the standard domain CHECK.") : tr("Registered the domain as MAM-managed."));
				}
				else if(missing)
					fail(tr("The protected domain is missing its standard CHECK."));
			}
			catch(Exception &error)
			{
				fail(error.getErrorMessage());
			}
		}
	}

	void problem(Table *table, const QString &message)
	{
		result.problems.append(table->getSignature() + QStringLiteral(" — ") + message);
	}

	void repaired(Table *table, const QString &message)
	{
		table->resetHashCode();
		updated.insert(table);
		result.repairs.append(table->getSignature() + QStringLiteral(" — ") + message);
	}

	bool repair(Table *table, BaseObject *object, const QString &message, const std::function<void()> &apply,
				std::optional<Operation::OperType> operation = Operation::ObjModified)
	{
		if(!canEdit(model) || !canEdit(table) || !canEdit(object) ||
		   (table->getSchema() && !canEdit(table->getSchema()) && !table->getSchema()->isSystemObject()))
		{
			problem(table, tr("%1 needs a repair but is protected.").arg(object->getName()));
			return false;
		}

		try
		{
			if(operations && operation)
				operations->registerObject(object, *operation, -1, table);
			apply();
			repaired(table, message);
			return true;
		}
		catch(Exception &error)
		{
			if(operations)
				throw;
			problem(table, error.getErrorMessage());
			return false;
		}
	}

	void recordAddition(Table *table, TableObject *object)
	{
		if(!operations)
			return;
		try
		{
			operations->registerObject(object, Operation::ObjCreated, -1, table);
		}
		catch(...)
		{
			table->removeObject(object);
			throw;
		}
	}

	bool addConstraint(Table *table, const QString &name, ConstraintType type, const Columns &columns,
					   Table *target = nullptr, Column *target_key = nullptr, const QString &expression = {})
	{
		if(!nameAvailable(table, name, type))
			return false;
		const auto description = target ?
			tr("Added foreign key %1 referencing %2.").arg(name, target->getSignature()) :
			tr("Added constraint %1 (%2).").arg(name, ~type);
		const bool added = repair(table, table, description, [&] {
			auto constraint = std::make_unique<Constraint>();
			constraint->setName(name);
			constraint->setConstraintType(type);
			constraint->addColumns(columns, Constraint::SourceCols);
			if(type == ConstraintType::Check)
				constraint->setExpression(expression);
			if(target)
			{
				constraint->setReferencedTable(target);
				constraint->addColumn(target_key, Constraint::ReferencedCols);
				if(columns.front()->getName().startsWith(target_key->getName() + '_'))
					constraint->setActionType(ActionType::Cascade, Constraint::DeleteAction);
			}
			table->addConstraint(constraint.get());
			recordAddition(table, constraint.get());
			constraint.release();
		}, std::nullopt);
		if(added && type == ConstraintType::ForeignKey)
			refresh_foreign_keys.insert(table);
		if(added && type == ConstraintType::PrimaryKey)
			primary_key_added = true;
		return added;
	}

	bool nameAvailable(Table *table, const QString &name, ConstraintType type)
	{
		if(name.toUtf8().size() <= BaseObject::ObjectNameMaxLength && !table->getConstraint(name) &&
		   ((type == ConstraintType::ForeignKey || type == ConstraintType::Check) ||
		    !Mdm::relationNameExists(model, table->getSchema(), name)))
			return true;
		problem(table, tr("The name %1 is already in use or exceeds PostgreSQL’s length limit.").arg(name));
		return false;
	}

	void renameConstraint(Table *table, Constraint *constraint, const QString &name)
	{
		const auto old_name = constraint->getName();
		if(old_name == name || !nameAvailable(table, name, constraint->getConstraintType()))
			return;
		if(repair(table, constraint, tr("Renamed constraint %1 to %2.").arg(old_name, name),
				  [&] { constraint->setName(name); }) && constraint->getConstraintType() == ConstraintType::ForeignKey)
			refresh_foreign_keys.insert(table);
	}

	std::optional<Module> identifyModule(Table *table, bool report_path)
	{
		if(Mdm::isExternal(table))
		{
			if(const auto module = Mdm::describe(table))
				return Module{table, module->key, module->fullMnemonic(), false};
			return {};
		}
		if(!table->getColumnCount())
			return {};
		const bool translation = Mdm::isLanguageExtension(table);
		static const QRegularExpression key_pattern(QStringLiteral("^((?:[a-z][a-z0-9]{2})+?)(?:_l)?_$"));
		auto *primary = table->getPrimaryKey();
		auto *key = primary && primary->getColumnCount(Constraint::SourceCols) == 1 ?
			primary->getColumn(0, Constraint::SourceCols) : table->getColumn(0u);
		auto name = key->getName();
		const auto match = key_pattern.match(name);
		if(!match.hasMatch() || translation != name.endsWith("_l_"))
			return {};

		const QString id = match.captured(1);
		const QString path = id.chopped(3);
		const QString table_name = table->getName();
		if(!path.isEmpty() && !table_name.startsWith(path + '_'))
		{
			if(report_path)
				problem(table, tr("The table path does not match the first key column %1.").arg(name));
			return {};
		}
		return Module{table, key, id, translation};
	}

	void verifyPrimaryKey(const Module &module)
	{
		auto *table = module.table;
		auto *key = module.key;
		auto *primary = table->getPrimaryKey();
		const auto name = key->getName();
		if(key != table->getColumn(0u))
		{
			if(key->isAddedByRelationship())
				problem(table, tr("The primary key column %1 must be first.").arg(name));
			else
				repair(table, key, tr("Moved primary key column %1 to the first position.").arg(name),
					   [&] { Mdm::putPrimaryKeyFirst(table, key); });
		}
		if(!referenceType(key).isExactTo(PgSqlType(keyType(table))) ||
		   (Mdm::isNamespace(table) && (key->getType().isSerialType() || key->isIdentity())))
			problem(table, tr("The key column %1 needs the standard %2 type and allocation.").arg(name, keyType(table)));
		if(!primary)
		{
			addConstraint(table, name, ConstraintType::PrimaryKey, {key});
			primary = table->getPrimaryKey();
		}
		else if(primary->getColumns(Constraint::SourceCols) == Columns{key} && !primary->isSQLDisabled())
			renameConstraint(table, primary, name);
		else
		{
			problem(table, tr("The primary key must be active and use only %1.").arg(name));
			return;
		}
		if(primary)
			modules.push_back(module);
	}

	void ensureUnique(Table *table, const QString &name, const Columns &columns)
	{
		std::vector<Constraint *> equivalent;
		for(auto *object : *table->getObjectList(ObjectType::Constraint))
		{
			auto *constraint = static_cast<Constraint *>(object);
			if(constraint->getConstraintType() != ConstraintType::Unique ||
			   constraint->isSQLDisabled() || constraint->isDeferrable() || constraint->isNullsNotDistinct() ||
			   constraint->getColumns(Constraint::SourceCols) != columns)
				continue;
			if(constraint->getName() == name)
				return;
			equivalent.push_back(constraint);
		}
		if(equivalent.size() == 1)
			renameConstraint(table, equivalent.front(), name);
		else if(equivalent.empty())
			addConstraint(table, name, ConstraintType::Unique, columns);
		else
			problem(table, tr("Several unique constraints match %1.").arg(name));
	}

	void requireNotNull(Table *table, Column *column, bool expected)
	{
		if(column->isNotNull() != expected)
		{
			const auto name = column->getName();
			const auto description = expected ? tr("Made column %1 required.").arg(name) :
												tr("Made column %1 nullable.").arg(name);
			if(repair(table, column, description, [&] { column->setNotNull(expected); }) &&
			   table->isConstraintRefColumn(column, ConstraintType::ForeignKey))
				refresh_foreign_keys.insert(table);
		}
	}

	void standardConstraints(const Module &module)
	{
		auto *table = module.table;
		const auto &id = module.id;
		if(Mdm::isNamespace(table))
		{
			if(table->getColumnCount() != 1)
				problem(table, tr("A namespace can only contain its primary key column."));
			const auto name = QStringLiteral("empty_ac");
			const auto isEmptyCheck = [](Constraint *constraint) {
				return constraint->getConstraintType() == ConstraintType::Check && !constraint->isSQLDisabled() &&
					   constraint->getExpression().trimmed().compare(QStringLiteral("false"), Qt::CaseInsensitive) == 0;
			};
			if(auto *constraint = table->getConstraint(name); constraint && isEmptyCheck(constraint))
				return;
			std::vector<Constraint *> checks;
			for(auto *object : *table->getObjectList(ObjectType::Constraint))
			{
				auto *check = static_cast<Constraint *>(object);
				if(isEmptyCheck(check))
					checks.push_back(check);
			}
			if(checks.size() == 1)
				renameConstraint(table, checks.front(), name);
			else if(checks.empty())
				addConstraint(table, name, ConstraintType::Check, {}, nullptr, nullptr, QStringLiteral("false"));
			else
				problem(table, tr("Several CHECK constraints match %1.").arg(name));
			return;
		}

		if(table->getName().endsWith("_d"))
		{
			standardTextCheck(module, table->getColumn("name"), true);
			standardTextCheck(module, table->getColumn("description"), false);
			for(const auto &column_name : {QStringLiteral("name"), QStringLiteral("ordinal")})
				if(auto *column = table->getColumn(column_name))
				{
					requireNotNull(table, column, true);
					ensureUnique(table, id + '_' + column_name + QStringLiteral("_au"), {column});
				}
			if(!table->getColumn("name"))
				problem(table, tr("The dictionary needs a name column."));
			if(auto *column = table->getColumn("activeFlag"))
				requireNotNull(table, column, true);
		}

		if(table->getName().endsWith("_e"))
		{
			standardTextCheck(module, table->getColumn("label"), true);
			standardTextCheck(module, table->getColumn("description"), false);
			for(const auto &column_name : {QStringLiteral("code"), QStringLiteral("label")})
				if(auto *column = table->getColumn(column_name))
				{
					requireNotNull(table, column, true);
					ensureUnique(table, id + '_' + column_name + "_au", {column});
				}
				else
					problem(table, tr("The enum needs a %1 column.").arg(column_name));
			for(auto *object : *table->getObjectList(ObjectType::Column))
				if(Mdm::isAuditColumn(object->getName()))
					problem(table, tr("Enum tables do not use audit column %1.").arg(object->getName()));
			return;
		}

		auditColumns(module);
		if(!module.translation)
			return;

		Table *owner = nullptr;
		for(const auto &[target, key] : targets_by_id.value(id))
			if(!Mdm::isExternal(target) && !Mdm::isNamespace(target) && target->getSchema() == table->getSchema() &&
			   Mdm::translationTableName(target->getName()) == table->getName())
			{
				if(owner)
				{
					problem(table, tr("Several main tables match this translation table."));
					return;
				}
				owner = target;
			}
		if(!owner)
		{
			problem(table, tr("The corresponding main table with module ID %1 is missing.").arg(id));
			return;
		}
		auto *owner_key = table->getColumn(id + QStringLiteral("__"));
		auto *language = table->getColumn("languageCode");
		if(owner_key && language)
		{
			requireNotNull(table, owner_key, true);
			requireNotNull(table, language, true);
			ensureUnique(table, id + QStringLiteral("_l_language_au"), {owner_key, language});
			const auto catalog_field = owner->getName().endsWith("_d") ? QStringLiteral("name") :
									   owner->getName().endsWith("_e") ? QStringLiteral("label") : QString();
			if(!catalog_field.isEmpty())
				if(auto *translated = table->getColumn(catalog_field))
					ensureUnique(table, id + "_l_" + catalog_field + "_au", {language, translated});
			auto type = language->getType();
			if(type.getTypeName(false) != QStringLiteral("character varying") && type.getTypeName(false) != QStringLiteral("varchar"))
				problem(table, tr("The languageCode column must use varchar."));
		}
		else
			problem(table, tr("The translation table needs both the owner key and languageCode."));

		for(auto *object : *table->getObjectList(ObjectType::Column))
		{
			auto *column = static_cast<Column *>(object);
			const auto name = column->getName();
			if(column == module.key || column == owner_key || column == language || Mdm::isAuditColumn(name))
				continue;
			if(auto *original = owner->getColumn(name); Mdm::isTranslatableColumn(owner, original))
			{
				const bool single_line = (owner->getName().endsWith("_d") && name == "name") ||
										 (owner->getName().endsWith("_e") && name == "label");
				standardTextCheck(module, column, single_line);
				requireNotNull(table, column, false);
				if(!column->getType().isExactTo(original->getType()))
					problem(table, tr("Translated column %1 must match the main column’s type and parameters.").arg(name));
			}
			else
				problem(table, tr("Column %1 has no translatable main column.").arg(name));
		}
	}

	void standardTextCheck(const Module &module, Column *column, bool single_line)
	{
		if(!column)
			return;
		auto *table = module.table;
		const auto name = column->getName() + "_nonBlank_ac";
		const auto legacy_name = module.id + (module.translation ? "_l_" : "_") + name;
		const auto preset = single_line ? Mdm::ConstraintPreset::SingleLine : Mdm::ConstraintPreset::Nonblank;
		const auto expression = Mdm::fieldCheckExpression(preset, column->getName(true));
		auto *existing = table->getConstraint(name);
		if(auto *legacy = table->getConstraint(legacy_name); legacy && legacy->getConstraintType() == ConstraintType::Check)
		{
			renameConstraint(table, legacy, name);
			if(legacy->getName() == name)
				existing = legacy;
			else if(!existing)
				return;
		}
		if(existing)
		{
			if(existing->getConstraintType() != ConstraintType::Check)
				problem(table, tr("The name %1 is already in use.").arg(name));
			else if(existing->getExpression() != expression)
				repair(table, existing, tr("Updated text constraint %1.").arg(name), [&] { existing->setExpression(expression); });
		}
		else
			addConstraint(table, name, ConstraintType::Check, {}, nullptr, nullptr, expression);
	}

	void translationChecks(const Module &module)
	{
		auto *table = module.table;
		auto *owner = Mdm::translationOwner(table);
		if(!owner)
			return;
		const auto declared = [](const QString &name) { return name.endsWith("_sc") || name.endsWith("_c"); };
		QSet<QString> expected;
		for(auto *object : *owner->getObjectList(ObjectType::Constraint))
		{
			auto *source = static_cast<Constraint *>(object);
			const auto name = source->getName();
			if(source->getConstraintType() != ConstraintType::Check || source->isSQLDisabled() || !declared(name))
				continue;
			const auto columns = Mdm::checkColumns(owner, source->getExpression());
			if(columns.size() != 1)
				continue;
			auto *original = *columns.cbegin();
			auto *column = table->getColumn(original->getName());
			if(!column || !Mdm::isTranslatableColumn(owner, original))
				continue;
			expected.insert(name);
			const auto translated = Mdm::rebindCheckColumn(owner, source->getExpression(), original, column->getName());
			if(!translated)
			{
				problem(table, tr("Could not copy the translated CHECK %1.").arg(name));
				continue;
			}
			const auto expression = QStringLiteral("%1 IS NULL OR (%2)").arg(column->getName(true), *translated);
			if(auto *existing = table->getConstraint(name))
			{
				if(existing->getConstraintType() != ConstraintType::Check)
					problem(table, tr("The name %1 is already in use.").arg(name));
				else if(existing->getExpression() != expression)
					repair(table, existing, tr("Updated translated CHECK %1.").arg(name), [&] { existing->setExpression(expression); });
			}
			else
				addConstraint(table, name, ConstraintType::Check, {}, nullptr, nullptr, expression);
		}

		const auto constraints = *table->getObjectList(ObjectType::Constraint);
		const auto prefix = module.id + "_l_";
		if(auto *legacy = table->getConstraint(prefix + "languageCode_ac");
		   legacy && legacy->getConstraintType() == ConstraintType::Check)
			renameConstraint(table, legacy, "languageCode_ac");
		const auto catalog_field = owner->getName().endsWith("_d") ? QStringLiteral("name") :
								   owner->getName().endsWith("_e") ? QStringLiteral("label") : QString();
		for(auto *object : constraints)
		{
			auto *constraint = static_cast<Constraint *>(object);
			auto type = constraint->getConstraintType();
			const auto name = constraint->getName();
			if(type == ConstraintType::Check && declared(name))
			{
				if(!expected.contains(name))
				{
					if(owner->getConstraint(name))
						problem(table, tr("Unexpected constraint %1 on a language extension.").arg(name));
					else
						repair(table, constraint, tr("Removed obsolete translated CHECK %1.").arg(name), [&] { table->removeObject(constraint); });
				}
				continue;
			}
			if(type == ConstraintType::PrimaryKey)
				continue;
			if(type == ConstraintType::Unique &&
			   (name == prefix + "language_au" ||
				(!catalog_field.isEmpty() && table->getColumn(catalog_field) && name == prefix + catalog_field + "_au")))
				continue;
			if(type == ConstraintType::Check)
			{
				if(name == "languageCode_ac" || name == prefix + "languageCode_ac")
					continue;
				const auto columns = Mdm::checkColumns(table, constraint->getExpression());
				if(columns.size() == 1)
				{
					const auto column = (*columns.cbegin())->getName();
					if(name == column + "_nonBlank_ac" && Mdm::isTranslatableColumn(owner, owner->getColumn(column)))
						continue;
				}
			}
			if(type == ConstraintType::ForeignKey && constraint->getColumnCount(Constraint::SourceCols) == 1)
			{
				const auto name = constraint->getColumn(0, Constraint::SourceCols)->getName();
				if((name == module.id + "__" && constraint->getReferencedTable() == owner) || Mdm::isAuditForeignKey(constraint))
					continue;
			}
			problem(table, tr("Unexpected constraint %1 on a language extension.").arg(name));
		}
		for(auto *object : *model->getObjectList(ObjectType::Table))
			for(auto *item : *static_cast<Table *>(object)->getObjectList(ObjectType::Constraint))
				if(auto *key = static_cast<Constraint *>(item); key->getConstraintType() == ConstraintType::ForeignKey &&
				   key->getReferencedTable() == table)
					problem(table, tr("Unexpected incoming foreign key %1.").arg(key->getName()));
	}

	void auditColumns(const Module &module)
	{
		auto *table = module.table;
		if(table->getName() == QStringLiteral("std_device") || table->getName() == QStringLiteral("stdusr_session"))
			return;
		for(const auto &role : {QStringLiteral("created"), QStringLiteral("changed")})
		{
			auto *timestamp = table->getColumn(role + QStringLiteral("Dati"));
			if(!timestamp)
				timestamp = table->getColumn(role + QStringLiteral("_dati"));
			auto *actor = table->getColumn(QStringLiteral("stdusr_") + role);
			const bool creation = role == QStringLiteral("created");
			const bool required_pair = creation || module.translation || table->getName().endsWith("_d");
			if(!timestamp || !actor)
			{
				if(required_pair || timestamp || actor)
					problem(table, tr("The %1 audit pair is incomplete.").arg(role));
			}
			if(actor)
				requireNotNull(table, actor, creation);
			if(timestamp)
			{
				requireNotNull(table, timestamp, creation);
				auto type = timestamp->getType();
				const auto base = ~type;
				if(type.getDimension() != 0 ||
				   (base != QStringLiteral("timestamptz") && base != QStringLiteral("timestamp with time zone")))
					problem(table, tr("Audit column %1 must use timestamptz.").arg(timestamp->getName()));
			}
		}
	}

	void index(Table *table, Constraint *key, const QString &name, Column *column)
	{
		const auto index_name = Mdm::foreignKeyIndexName(name);
		if(Mdm::isForeignKeyIndex(table->getIndex(index_name), column))
		{
			std::vector<Index *> duplicates;
			for(auto *object : *table->getObjectList(ObjectType::Index))
				if(auto *index = static_cast<Index *>(object); index->getName().endsWith("_i") &&
				   Mdm::isForeignKeyIndex(index, column) && index->getReferences().empty())
					duplicates.push_back(index);
			for(auto *duplicate : duplicates)
				if(repair(table, duplicate, tr("Removed redundant FK index %1.").arg(duplicate->getName()),
						  [&] { table->removeObject(duplicate); }, Operation::ObjRemoved) && !operations)
					delete duplicate;
			return;
		}
		if(index_name.toUtf8().size() > BaseObject::ObjectNameMaxLength ||
		   Mdm::relationNameExists(model, table->getSchema(), index_name))
		{
			problem(table, tr("The required FK index name %1 is unavailable.").arg(index_name));
			return;
		}
		std::vector<Index *> candidates;
		for(auto *object : *table->getObjectList(ObjectType::Index))
			if(auto *candidate = static_cast<Index *>(object); Mdm::isForeignKeyIndex(candidate, column))
				candidates.push_back(candidate);
		if(candidates.size() > 1)
			problem(table, tr("Several indexes match foreign key %1.").arg(name));
		else if(candidates.size() == 1)
		{
			auto *existing = candidates.front();
			repair(table, existing, tr("Renamed index %1 to %2.").arg(existing->getName(), index_name),
				   [&] { existing->setName(index_name); });
		}
		else
			repair(table, key, tr("Added index %1 for foreign key %2.").arg(index_name, name), [&] {
				auto created = Mdm::makeForeignKeyIndex(name, column);
				table->addIndex(created.get());
				recordAddition(table, created.get());
				created.release();
			}, std::nullopt);
	}

	void foreignKeys(const Module &source)
	{
		auto *table = source.table;
		if(Mdm::isNamespace(table))
		{
			std::vector<Constraint *> keys;
			table->getForeignKeys(keys, true);
			if(!keys.empty())
				problem(table, tr("A namespace cannot own physical foreign keys."));
			return;
		}
		static const QRegularExpression pattern(QStringLiteral("^((?:[a-z][a-z0-9]{2})+)_(?:_)?(?:[a-z][A-Za-z0-9]*)?$"));
		std::vector<Constraint *> keys;
		table->getForeignKeys(keys, true);

		for(auto *object : *table->getObjectList(ObjectType::Column))
		{
			auto *column = static_cast<Column *>(object);
			const auto name = column->getName();
			// The migration workflow derives and checks the audit FKs and their indexes.
			if(column == source.key || Mdm::isAuditColumn(name))
				continue;
			if(source.translation && name != source.id + "__")
				continue;
			const auto match = pattern.match(name);
			if(!match.hasMatch())
				continue;
			const auto target_id = match.captured(1);
			std::vector<Constraint *> existing;
			for(auto *key : keys)
				if(key->isColumnExists(column, Constraint::SourceCols))
					existing.push_back(key);

			auto *key = existing.size() == 1 ? existing.front() : nullptr;
			const auto allowed = [&](Table *target, Column *target_key) {
				if(!target || !target_key || Mdm::isNamespace(target) ||
				   target_key->getName() != target_id + '_' ||
				   !referenceType(column).isEquivalentTo(referenceType(target_key)))
					return false;
				if(!source.translation)
					return !Mdm::isLanguageExtension(target);
				return (target_id == source.id && name == source.id + QStringLiteral("__") &&
						target->getSchema() == table->getSchema() && Mdm::translationTableName(target->getName()) == table->getName()) ||
					   (target_id == QStringLiteral("stdusr") &&
						(name == QStringLiteral("stdusr_created") || name == QStringLiteral("stdusr_changed")));
			};

			if(!existing.empty() && (!key || key->isSQLDisabled() ||
			   key->getColumnCount(Constraint::SourceCols) != 1 || key->getColumnCount(Constraint::ReferencedCols) != 1 ||
			   !allowed(dynamic_cast<Table *>(key->getReferencedTable()), key->getColumn(0, Constraint::ReferencedCols))))
			{
				problem(table, tr("The foreign key on %1 has an unexpected definition.").arg(name));
				continue;
			}

			const auto constraint_name = source.translation ? Mdm::translationForeignKeyName(source.id, name) :
															 Mdm::foreignKeyConstraintName(source.id, name);
			if(!key)
			{
				std::vector<Target> matches, local;
				for(const auto &[target, target_key] : targets_by_id.value(target_id))
					if(allowed(target, target_key))
					{
						matches.emplace_back(target, target_key);
						if(target->getSchema() == table->getSchema())
							local.emplace_back(target, target_key);
					}
				const auto &targets = local.empty() ? matches : local;
				if(targets.size() != 1)
					problem(table, tr("Could not identify a unique compatible FK target for %1.").arg(name));
				else
				{
					const auto &[target, target_key] = targets.front();
					if(addConstraint(table, constraint_name, ConstraintType::ForeignKey, {column}, target, target_key))
						key = table->getConstraint(constraint_name);
				}
			}
			if(!key || key->getConstraintType() != ConstraintType::ForeignKey)
				continue;
			renameConstraint(table, key, constraint_name);
			const auto action = name.startsWith(target_id + QStringLiteral("__")) ? ActionType::Cascade : ActionType::NoAction;
			auto current_action = key->getActionType(Constraint::DeleteAction);
			if(current_action != action)
			{
				if(current_action == ActionType::NoAction || current_action == ActionType::Cascade)
					repair(table, key, tr("Changed ON DELETE for foreign key %1 from %2 to %3.")
						   .arg(key->getName(), ~current_action, ~ActionType(action)),
						   [&] { key->setActionType(action, Constraint::DeleteAction); });
				else
					problem(table, tr("Review the custom ON DELETE action on foreign key %1.").arg(key->getName()));
			}
			if(key->getName() == constraint_name)
				index(table, key, constraint_name, column);
		}

		for(auto *key : keys)
			if(!Mdm::isAuditForeignKey(key) && (key->getColumnCount(Constraint::SourceCols) != 1 ||
			   !pattern.match(key->getColumn(0, Constraint::SourceCols)->getName()).hasMatch()))
				problem(table, tr("Foreign key %1 needs a single source column named using the MDM convention.").arg(key->getName()));
	}

	void effectivity(Table *table)
	{
		if(Mdm::isLanguageExtension(table) || Mdm::isNamespace(table) ||
		   table->getName().endsWith("_e") || table->getName().endsWith("_r"))
			return;
		QStringList bounds;
		for(const auto &name : Mdm::effectivityColumns())
			if(table->getColumn(name))
				bounds << name;
		if(Mdm::mixesEffectivityTypes(bounds))
		{
			problem(table, tr("Choose a single Date or Dati effectivity family."));
			return;
		}
		const auto module = Mdm::describe(table);
		if(!module || bounds.isEmpty())
			return;
		const auto id = module->fullMnemonic();
		if(bounds.size() == 1)
		{
			ensureUnique(table, id + '_' + bounds.front() + "_au", {table->getColumn(bounds.front())});
			return;
		}
		const auto name = Mdm::effectivityConstraintName(table);
		auto *constraint = Mdm::standardEffectivityConstraint(table);
		if((constraint && constraint->isSQLDisabled()) || (!constraint && table->getConstraint(name)))
		{
			problem(table, tr("The standard effectivity constraint %1 has an unexpected definition.").arg(name));
			return;
		}
		if(constraint)
			renameConstraint(table, constraint, name);
		if(canEdit(model) && canEdit(table) && (!constraint || canEdit(constraint)))
			try
			{
				if(Mdm::syncEffectivityConstraint(model, operations, table, true))
					repaired(table, tr("Reconciled effectivity constraint %1.").arg(name));
			}
			catch(Exception &error)
			{
				if(operations)
					throw;
				problem(table, error.getErrorMessage());
			}
			catch(const std::exception &error)
			{
				if(operations)
					throw;
				problem(table, QString::fromUtf8(error.what()));
			}
		const auto lower = bounds.contains("effectiveDate") ? QStringLiteral("effectiveDate") : QStringLiteral("effectiveDati");
		const auto upper = bounds.contains("expiryDate") ? QStringLiteral("expiryDate") : QStringLiteral("expiryDati");
		const auto order_name = QStringLiteral("effectivity_ac");
		const auto expression = QStringLiteral("(\"%1\" IS NULL OR \"%2\" IS NULL OR \"%1\" %3 \"%2\")")
			.arg(lower, upper, lower.endsWith("Date") ? "<=" : "<");
		if(!table->getConstraint(order_name))
		{
			auto *legacy = table->getConstraint(id + "_effectivity_ac");
			if(!legacy)
				legacy = table->getConstraint(id + "_effectivity_c");
			if(legacy && legacy->getConstraintType() == ConstraintType::Check)
				renameConstraint(table, legacy, order_name);
			else
				addConstraint(table, order_name, ConstraintType::Check, {}, nullptr, nullptr, expression);
		}
	}

	void customNames(const Module &module)
	{
		auto *table = module.table;
		const auto prefix = module.id + (module.translation ? QStringLiteral("_l_") : QStringLiteral("_"));
		static const QRegularExpression label_pattern(QStringLiteral("^[a-z][A-Za-z0-9]*$"));
		static const QRegularExpression legacy_prefix(QStringLiteral("^(?:[a-z][a-z0-9]{2})+_(?:l_)?"));
		const auto getLabel = [&](const QString &name, const QString &suffix) {
			auto label = name.endsWith(suffix) ? name.chopped(2) : name;
			return label.startsWith(prefix) ? label.mid(prefix.size()) : label.remove(legacy_prefix);
		};
		for(auto *object : *table->getObjectList(ObjectType::Constraint))
		{
			auto *constraint = static_cast<Constraint *>(object);
			auto type = constraint->getConstraintType();
			if(module.translation)
				continue;
			if(type == ConstraintType::Check)
			{
				const auto name = constraint->getName();
				auto suffix = name.endsWith("_ac") ? QStringLiteral("_ac") :
					name.endsWith("_sc") ? QStringLiteral("_sc") : QStringLiteral("_c");
				auto label = name.endsWith(suffix) ? name.chopped(suffix.size()) : name;
				if(label.startsWith(prefix))
					label.remove(0, prefix.size());
				bool parsed;
				const auto columns = Mdm::checkColumns(table, constraint->getExpression(), &parsed);
				const auto column_prefix = columns.size() == 1 ? (*columns.cbegin())->getName() + "_" : QString();
				if(!column_prefix.isEmpty() && label.startsWith(column_prefix))
					label.remove(0, column_prefix.size());
				if(suffix == "_sc")
				{
					const auto presets = Mdm::standardCheckPresets({columns.cbegin(), columns.cend()});
					if(std::none_of(presets.cbegin(), presets.cend(), [&label](auto preset) {
						return Mdm::fieldCheckLabel(preset) == label;
					}) && (columns.size() < 2 || !Mdm::isStandardMultiColumnCheck(table, constraint->getExpression())))
						suffix = "_c";
				}
				const bool unnamed_column_check = label.isEmpty() && !column_prefix.isEmpty() && suffix == "_c";
				if(!parsed || (!unnamed_column_check && !label_pattern.match(label).hasMatch()))
				{
					problem(table, tr("Cannot determine a valid CHECK name for %1.").arg(name));
					continue;
				}
				renameConstraint(table, constraint, column_prefix + label + suffix);
				continue;
			}
			const QString suffix = type == ConstraintType::Unique ? QStringLiteral("_u") :
								   type == ConstraintType::Exclude ? QStringLiteral("_e") : QString();
			if(suffix.isEmpty())
				continue;
			const auto name = constraint->getName();
			if(name.startsWith(prefix) && name.endsWith("_a" + suffix.mid(1)) &&
			   label_pattern.match(name.mid(prefix.size()).chopped(3)).hasMatch())
				continue;
			const auto label = getLabel(name, suffix);
			if(label_pattern.match(label).hasMatch())
				renameConstraint(table, constraint, prefix + label + suffix);
			else
				problem(table, tr("Constraint %1 needs a camelCase label and the name form %2<label>%3.").arg(name, prefix, suffix));
		}
		std::vector<Constraint *> keys;
		table->getForeignKeys(keys, true);
		QSet<Index *> dedicated;
		for(auto *key : keys)
			if(auto *candidate = Mdm::foreignKeyIndex(table, key))
				dedicated.insert(candidate);
		auto *created_by = table->getColumn("stdusr_created");
		auto *changed_by = table->getColumn("stdusr_changed");
		for(auto *object : *table->getObjectList(ObjectType::Index))
		{
			auto *candidate = static_cast<Index *>(object);
			if(dedicated.contains(candidate) ||
			   (created_by && Mdm::isForeignKeyIndex(candidate, created_by)) ||
			   (changed_by && Mdm::isForeignKeyIndex(candidate, changed_by)))
				continue;
			const auto name = candidate->getName();
			if(name.endsWith("_f"))
			{
				problem(table, tr("Index %1 has no matching dedicated FK definition.").arg(name));
				continue;
			}
			const auto label = getLabel(name, QStringLiteral("_i"));
			if(!label_pattern.match(label).hasMatch())
			{
				problem(table, tr("Index %1 needs a camelCase label and the name form %2<label>_i.").arg(name, prefix));
				continue;
			}
			const auto expected = prefix + label + QStringLiteral("_i");
			if(name == expected)
				continue;
			if(expected.toUtf8().size() > BaseObject::ObjectNameMaxLength ||
			   Mdm::relationNameExists(model, table->getSchema(), expected))
				problem(table, tr("The custom index name %1 is unavailable.").arg(expected));
			else
				repair(table, candidate, tr("Renamed index %1 to %2.").arg(name, expected),
					   [&] { candidate->setName(expected); });
		}
	}

public:
	Verifier(DatabaseModel *model, OperationList *operations) : model(model), operations(operations) {}

	Mdm::Verification run(Table *only)
	{
		std::vector<Module> candidates;
		QHash<QPair<BaseObject *, QString>, int> mnemonic_counts, name_counts;
		for(auto *object : *model->getObjectList(ObjectType::Table))
			if(const auto candidate = identifyModule(static_cast<Table *>(object), !only || object == only))
			{
				candidates.push_back(*candidate);
				if(!candidate->translation)
				{
					auto *schema = candidate->table->getSchema();
					const auto path = candidate->id.chopped(3);
					++mnemonic_counts[{schema, candidate->id}];
					++name_counts[{schema, path + '_' + Mdm::moduleName(candidate->table->getName(), path)}];
				}
			}
		if(!only && (!candidates.empty() || !model->getMigrationProjection().value("project").toString().isEmpty()))
			verifyDomains();
		for(const auto &candidate : candidates)
		{
			auto *table = candidate.table;
			if(only && table != only)
				continue;
			auto *schema = table->getSchema();
			const auto path = candidate.id.chopped(3);
			const auto name = Mdm::moduleName(table->getName(), path);
			const bool mnemonic_conflict = mnemonic_counts.value({schema, candidate.id}) > 1;
			const bool name_conflict = !candidate.translation && name_counts.value({schema, path + '_' + name}) > 1;
			if(mnemonic_conflict)
				problem(table, tr("The full mnemonic %1 is shared by multiple modules in this schema. Resolve the conflict manually.").arg(candidate.id));
			if(name_conflict)
				problem(table, tr("The module name %1 is shared by multiple modules in this namespace. Resolve the conflict manually.").arg(name));
			if(mnemonic_conflict || Mdm::isExternal(table))
				continue;
			if(!name_conflict)
				verifyPrimaryKey(candidate);
			// A local name conflict does not invalidate an unambiguous FK target with an active PK.
			else if(auto *primary = table->getPrimaryKey(); primary && !primary->isSQLDisabled() &&
					primary->getColumns(Constraint::SourceCols) == Columns{candidate.key})
				targets_by_id[candidate.id].append({table, candidate.key});
		}
		for(const auto &module : modules)
			if(!module.translation)
				targets_by_id[module.id].append({module.table, module.key});
		for(auto *object : *model->getObjectList(ObjectType::Table))
			if(auto *table = static_cast<Table *>(object); Mdm::isExternal(table) || (only && table != only))
				if(const auto identity = Mdm::describe(table); identity &&
				   mnemonic_counts.value({table->getSchema(), identity->fullMnemonic()}) <= 1)
					targets_by_id[identity->fullMnemonic()].append({table, identity->key});

		for(const auto &module : modules)
		{
			if(only && module.table != only)
				continue;
			standardConstraints(module);
			foreignKeys(module);
			effectivity(module.table);
			customNames(module);
		}
		for(const auto &module : modules)
			if(module.translation && (!only || module.table == only || Mdm::translationOwner(module.table) == only))
				translationChecks(module);
		// Settle table geometry first. Physical index and CHECK changes alone do not need a relationship refresh.
		const auto &tables = *model->getObjectList(ObjectType::Table);
		for(auto *object : tables)
			if(auto *table = static_cast<Table *>(object); updated.contains(table))
				table->setModified(true);

		for(auto *object : tables)
		{
			auto *table = static_cast<Table *>(object);
			if(!primary_key_added && !refresh_foreign_keys.contains(table))
				continue;
			try
			{
				model->updateTableFKRelationships(table);
			}
			catch(Exception &error)
			{
				if(operations)
					throw;
				problem(table, error.getErrorMessage());
			}
		}
		if(!result.repairs.isEmpty())
			model->setInvalidated(true);
		return result;
	}
};
}

Mdm::Verification Mdm::verify(DatabaseModel *model, Table *only, OperationList *operations)
{
	return Verifier(model, operations).run(only);
}
