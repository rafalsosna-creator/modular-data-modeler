/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#include "mdm.h"
#include "baserelationship.h"
#include "databasemodel.h"
#include <QRegularExpression>

std::optional<Mdm::Module> Mdm::describe(Table *table)
{
	if(!table || !table->getPrimaryKey())
		return {};

	Constraint *primary = table->getPrimaryKey();
	if(primary->getColumnCount(Constraint::SourceCols) != 1)
		return {};

	Column *key = primary->getColumn(0, Constraint::SourceCols);
	static const QRegularExpression key_pattern(QStringLiteral("^((?:[A-Za-z][A-Za-z0-9]{2})*)([A-Za-z][A-Za-z0-9]{2})_$"));
	const auto match = key_pattern.match(key->getName());
	const auto path = match.captured(1);
	if(!match.hasMatch() || (!path.isEmpty() && !table->getName().startsWith(path + '_')))
		return {};

	return Module {path, match.captured(2), key};
}

bool Mdm::isNamespace(Table *table)
{
	return table && table->getName().endsWith(QStringLiteral("_m"));
}

bool Mdm::isDictionary(Table *table)
{
	return table && (table->getName().endsWith(QStringLiteral("_d")) ||
					 table->getName().endsWith(QStringLiteral("_e")));
}

Table *Mdm::findModule(DatabaseModel *model, BaseObject *schema, const QString &mnemonic, bool *ambiguous)
{
	if(ambiguous)
		*ambiguous = false;

	if(mnemonic.isEmpty())
		return nullptr;

	Table *result = nullptr;
	for(auto *object : *model->getObjectList(ObjectType::Table))
	{
		if(object->getSchema() != schema)
			continue;

		auto *table = static_cast<Table *>(object);
		const auto module = describe(table);
		if(!module || module->fullMnemonic() != mnemonic)
			continue;

		if(result)
		{
			if(ambiguous)
				*ambiguous = true;
			return nullptr;
		}
		result = table;
	}
	return result;
}

Table *Mdm::physicalTarget(DatabaseModel *model, Table *table)
{
	while(isNamespace(table))
	{
		const auto module = describe(table);
		if(!module || table->getColumnCount() != 1)
			return nullptr;

		table = findModule(model, table->getSchema(), module->path);
	}
	return table;
}

QString Mdm::foreignKeyColumn(const QString &key, Kind kind, const QString &role)
{
	return key + (kind == Kind::Ownership ? QStringLiteral("_") : QString()) + role;
}

void Mdm::recordLinkIntent(Column *column, bool outside_path, const QString &namespace_target)
{
	if(outside_path || !namespace_target.isEmpty())
		column->setAlias((outside_path ? QStringLiteral("@x:") : QStringLiteral("@m:")) + namespace_target);
}

std::optional<Mdm::Link> Mdm::describeLink(BaseRelationship *relationship)
{
	if(relationship->getRelationshipType() != BaseRelationship::RelationshipFk)
		return {};

	auto *fk = relationship->getReferenceForeignKey();
	if(!fk || fk->getColumnCount(Constraint::SourceCols) != 1 ||
			  fk->getColumnCount(Constraint::ReferencedCols) != 1)
		return {};

	auto *source = dynamic_cast<Table *>(fk->getParentTable());
	auto *target = dynamic_cast<Table *>(fk->getReferencedTable());
	const auto target_module = describe(target);
	const auto source_module = describe(source);
	if(!source_module || !target_module || isNamespace(source) || isNamespace(target) ||
											  fk->getColumn(0, Constraint::ReferencedCols) != target_module->key)
		return {};

	auto *column = fk->getColumn(0, Constraint::SourceCols);
	const auto key_name = target_module->key->getName();
	if(!column->getName().startsWith(key_name))
		return {};

	QString role = column->getName().mid(key_name.size());
	const bool direct_dictionary = isDictionary(target) && source->getSchema() == target->getSchema() &&
									  source_module->fullMnemonic() == target_module->path;
	Kind kind = direct_dictionary ? Kind::Descriptive : Kind::Reference;
	if(role.startsWith('_'))
	{
		kind = Kind::Ownership;
		role.remove(0, 1);
	}
	bool in_path = kind == Kind::Descriptive;
	Table *graphical_target = target;
	auto *model = dynamic_cast<DatabaseModel *>(source->getDatabase());
	const QString intent = column->getAlias();
	if(model && (intent.startsWith(QStringLiteral("@m:")) || intent.startsWith(QStringLiteral("@x:"))))
	{
		auto *namespace_target = findModule(model, source->getSchema(), intent.mid(3));
		if(isNamespace(namespace_target) && physicalTarget(model, namespace_target) == target)
			graphical_target = namespace_target;
	}

	if(kind == Kind::Ownership && !source_module->path.isEmpty())
	{
		if(model)
		{
			auto *parent = findModule(model, source->getSchema(), source_module->path);
			if(graphical_target == target && !intent.startsWith(QStringLiteral("@x:")) && physicalTarget(model, parent) == target)
				graphical_target = parent;
			in_path = parent == graphical_target;
		}
	}
	return Link {kind, role, column->isNotNull(), in_path, graphical_target};
}
