/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#include "mdmstandardcolumns.h"
#include "databasemodel.h"
#include "index.h"
#include <QCoreApplication>
#include <memory>
#include <stdexcept>

namespace
{

QString tr(const char *text)
{
	return QCoreApplication::translate("MdmModuleForm", text);
}

Column *addColumn(Table *table, const QString &name, PgSqlType type, bool not_null, BaseObject *collation = nullptr)
{
	auto column = std::make_unique<Column>();
	column->setName(name);
	column->setType(type);
	column->setNotNull(not_null);
	if(collation)
		column->setCollation(collation);
	table->addColumn(column.get());
	return column.release();
}

void addForeignKey(DatabaseModel *model, Table *table, const QString &name, Column *column, Table *target,
				   Column *target_key, bool cascade)
{
	if(name == table->getName() || name == table->getPrimaryKey()->getName() ||
			Mdm::relationNameExists(model, table->getSchema(), name))
		throw std::runtime_error(tr("The generated index name %1 is already in use in the schema.").arg(name).toUtf8().constData());

	auto constraint = std::make_unique<Constraint>();
	constraint->setName(name);
	constraint->setConstraintType(ConstraintType::ForeignKey);
	constraint->setReferencedTable(target);
	constraint->addColumn(column, Constraint::SourceCols);
	constraint->addColumn(target_key, Constraint::ReferencedCols);
	if(cascade)
		constraint->setActionType(ActionType(ActionType::Cascade), Constraint::DeleteAction);
	table->addConstraint(constraint.get());
	constraint.release();

	auto index = Mdm::makeForeignKeyIndex(name, column);
	table->addIndex(index.get());
	index.release();
}

void addUnique(DatabaseModel *model, Table *table, const QString &name, std::initializer_list<Column *> columns)
{
	if(name == table->getName() || Mdm::relationNameExists(model, table->getSchema(), name))
		throw std::runtime_error(tr("The generated index name %1 is already in use in the schema.").arg(name).toUtf8().constData());
	auto unique = std::make_unique<Constraint>();
	unique->setName(name);
	unique->setConstraintType(ConstraintType::Unique);
	for(auto *column : columns)
		unique->addColumn(column, Constraint::SourceCols);
	table->addConstraint(unique.get());
	unique.release();
}

void addAuditColumns(DatabaseModel *model, Table *table, Mdm::TableKind kind, const QString &mnemonic, bool changes)
{
	const QString identity = QStringLiteral("stdusr");
	auto *user_table = mnemonic == identity && kind == Mdm::TableKind::Business ? table :
					   Mdm::findModule(model, table->getSchema(), identity);
	if(Mdm::isNamespace(user_table))
		user_table = nullptr;
	auto *user_key = user_table ? user_table->getPrimaryKey()->getColumn(0, Constraint::SourceCols) : nullptr;
	auto user_type = user_key ? user_key->getType() : PgSqlType(QStringLiteral("bigint"));
	if(user_type.isSerialType())
		user_type = user_type.getAliasType();

	const auto add_pair = [&](const QString &role, bool mandatory) {
		const auto actor = identity + '_' + role;
		auto *column = addColumn(table, actor, user_type, mandatory);
		addColumn(table, role + QStringLiteral("Dati"), PgSqlType::parseString(QStringLiteral("timestamp with time zone")), mandatory);
		if(user_key)
		{
			const auto name = kind == Mdm::TableKind::Translation ? Mdm::translationForeignKeyName(mnemonic, actor) :
							  Mdm::foreignKeyConstraintName(mnemonic, actor);
			addForeignKey(model, table, name, column, user_table, user_key, false);
		}
	};
	add_pair(QStringLiteral("created"), true);
	if(changes)
		add_pair(QStringLiteral("changed"), false);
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

std::unique_ptr<Index> Mdm::makeForeignKeyIndex(const QString &name, Column *column)
{
	auto index = std::make_unique<Index>();
	index->setName(name);
	index->setIndexingType(IndexingType(IndexingType::Btree));
	index->addIndexElement(column, nullptr, nullptr, false, true, false);
	return index;
}

bool Mdm::relationNameExists(DatabaseModel *model, BaseObject *schema, const QString &name)
{
	for(auto type : {ObjectType::Table, ObjectType::View, ObjectType::ForeignTable, ObjectType::Sequence})
	{
		for(auto *object : *model->getObjectList(type))
		{
			if(object->getSchema() != schema)
				continue;
			if(object->getName() == name)
				return true;
			if(type != ObjectType::Table && type != ObjectType::View)
				continue;

			auto *relation = static_cast<BaseTable *>(object);
			if(relation->getObject(name, ObjectType::Index))
				return true;
			if(type == ObjectType::Table)
			{
				auto *constraint = static_cast<Constraint *>(relation->getObject(name, ObjectType::Constraint));
				if(constraint && (constraint->getConstraintType() == ConstraintType::PrimaryKey ||
								  constraint->getConstraintType() == ConstraintType::Unique ||
								  constraint->getConstraintType() == ConstraintType::Exclude))
					return true;
			}
		}
	}
	return false;
}

bool Mdm::isTranslatableColumn(Table *owner, Column *column)
{
	if(!owner || !column || column->isGenerated() || column->getName() == QStringLiteral("languageCode"))
		return false;
	auto type = column->getType();
	return type.getDimension() == 0 && type.isCharacterType() &&
			!owner->isConstraintRefColumn(column, ConstraintType::PrimaryKey) &&
			!owner->isConstraintRefColumn(column, ConstraintType::ForeignKey);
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
	root->addColumn(key.get());
	key.release();
	root->addConstraint(primary.get());
	primary.release();
	addStandardColumns(model, root.get(), TableKind::Namespace, mnemonic, {}, nullptr, {});
	return root;
}

void Mdm::addStandardColumns(DatabaseModel *model, Table *table, TableKind kind, const QString &mnemonic,
							const ColumnOptions &options, Table *translation_owner, const QStringList &translated_columns)
{
	if(kind == TableKind::Namespace)
	{
		auto empty = std::make_unique<Constraint>();
		empty->setName(mnemonic + QStringLiteral("_empty_c"));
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
		addUnique(model, table, mnemonic + QStringLiteral("_l_language_u"), {owner_key, language});
		addForeignKey(model, table, translationForeignKeyName(mnemonic, owner_key->getName()), owner_key, translation_owner, target_key, true);
		for(const auto &name : translated_columns)
		{
			auto *source = translation_owner->getColumn(name);
			if(!isTranslatableColumn(translation_owner, source))
				throw std::runtime_error(tr("The selected column %1 is no longer available for translation.").arg(name).toUtf8().constData());
			addColumn(table, source->getName(), source->getType(), source->isNotNull(), source->getCollation());
		}
	}
	if(kind == TableKind::Dictionary)
	{
		auto *name = addColumn(table, QStringLiteral("name"), PgSqlType::parseString(QStringLiteral("varchar(120)")), true);
		addUnique(model, table, mnemonic + QStringLiteral("_name_u"), {name});
		if(options.description)
			addColumn(table, QStringLiteral("description"), PgSqlType(QStringLiteral("varchar")), false);
		if(options.ordinal)
			addColumn(table, QStringLiteral("ordinal"), table->getPrimaryKey()->getColumn(0, Constraint::SourceCols)->getType(), false);
		if(options.active_flag)
			addColumn(table, QStringLiteral("activeFlag"), PgSqlType(QStringLiteral("boolean")), false);
	}
	if(kind == TableKind::Enum)
	{
		addColumn(table, QStringLiteral("label"), PgSqlType::parseString(QStringLiteral("varchar(60)")), true);
		if(options.code)
			addColumn(table, QStringLiteral("code"), PgSqlType::parseString(QStringLiteral("varchar(30)")), false);
		if(options.description)
			addColumn(table, QStringLiteral("description"), PgSqlType(QStringLiteral("text")), false);
	}
	if(kind != TableKind::Enum)
		addAuditColumns(model, table, kind, mnemonic, kind == TableKind::Dictionary || kind == TableKind::Translation || options.changes);
}
