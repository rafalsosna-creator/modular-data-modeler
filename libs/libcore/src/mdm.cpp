/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#include "mdm.h"
#include "baserelationship.h"
#include "databasemodel.h"
#include <QCoreApplication>
#include <QFileInfo>
#include <QRegularExpression>
#include <algorithm>

bool Mdm::hasModelFileRole(const QString &filename, ModelFileRole role)
{
	const auto basename = QFileInfo(filename).fileName();
	const auto role_name = role == ModelFileRole::Current ? QStringLiteral("current.dbm") : QStringLiteral("changes.dbm");
	const auto suffix = '.' + role_name;
	// Existing diagrams can still use the original unprefixed name.
	return basename.compare(role_name, Qt::CaseInsensitive) == 0 ||
		   (basename.size() > suffix.size() && basename.endsWith(suffix, Qt::CaseInsensitive));
}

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

QString Mdm::moduleName(const QString &physical_name, const QString &path)
{
	auto name = path.isEmpty() ? physical_name : physical_name.mid(path.size() + 1);
	if(name.endsWith("_m") || name.endsWith("_d") || name.endsWith("_e") || name.endsWith("_r"))
		name.chop(2);
	return name;
}

Table *Mdm::findModuleByName(DatabaseModel *model, BaseObject *schema, const QString &path, const QString &name)
{
	for(auto *object : *model->getObjectList(ObjectType::Table))
	{
		auto *table = static_cast<Table *>(object);
		if(table->getSchema() != schema || isLanguageExtension(table))
			continue;
		const auto module = describe(table);
		if(module && module->path == path && moduleName(table->getName(), path) == name)
			return table;
	}
	return nullptr;
}

bool Mdm::isExternal(const BaseObject *object)
{
	auto *table = dynamic_cast<const Table *>(object);
	return table && table->getDiagramLayout().external_table.has_value();
}

bool Mdm::isNamespace(Table *table)
{
	return table && table->getName().endsWith(QStringLiteral("_m"));
}

static const QString DefaultRootAlias = QStringLiteral("@mdm-default-root");

bool Mdm::isDefaultRoot(Table *table)
{
	return isNamespace(table) && table->getAlias() == DefaultRootAlias;
}

bool Mdm::isRootModule(Table *table)
{
	const auto module = isNamespace(table) && !isExternal(table) ? describe(table) : std::nullopt;
	return module && module->path.isEmpty();
}

std::vector<Table *> Mdm::rootModules(DatabaseModel *model)
{
	std::vector<Table *> roots;
	for(auto *object : *model->getObjectList(ObjectType::Table))
		if(auto *table = static_cast<Table *>(object); isRootModule(table))
			roots.push_back(table);
	return roots;
}

bool Mdm::isRootHidden(Table *table)
{
	return isRootModule(table) && table->getDiagramLayout().root_hidden.value_or(isDefaultRoot(table));
}

void Mdm::setRootHidden(Table *table, bool hidden)
{
	auto layout = table->getDiagramLayout();
	layout.root_hidden = hidden;
	table->setDiagramLayout(layout);
}

void Mdm::markDefaultRoot(Table *table)
{
	table->setAlias(DefaultRootAlias);
}

std::vector<Table *> Mdm::defaultRoots(DatabaseModel *model, const BaseObject *schema)
{
	std::vector<Table *> roots;
	QSet<QString> mnemonics;
	for(auto *object : *model->getObjectList(ObjectType::Table))
	{
		auto *table = static_cast<Table *>(object);
		if((!schema || table->getSchema() == schema) && isDefaultRoot(table))
		{
			const auto module = describe(table);
			if(module && module->path.isEmpty() && !mnemonics.contains(module->mnemonic))
			{
				mnemonics.insert(module->mnemonic);
				roots.push_back(table);
			}
		}
	}
	return roots;
}

Table *Mdm::defaultRoot(DatabaseModel *model, const BaseObject *schema, const QString &mnemonic)
{
	for(auto *root : defaultRoots(model, schema))
		if(mnemonic.isEmpty() || describe(root)->mnemonic == mnemonic)
			return root;
	return nullptr;
}

QString Mdm::lastRootMnemonic(const DatabaseModel *model)
{
	return model->property("mdmLastRootMnemonic").toString();
}

void Mdm::setLastRootMnemonic(DatabaseModel *model, const QString &mnemonic)
{
	// An absent property means no choice has been made. An empty string selects the top level.
	model->setProperty("mdmLastRootMnemonic", mnemonic.isNull() ? QVariant() : QVariant(mnemonic));
}

bool Mdm::isDictionary(Table *table)
{
	return table && (table->getName().endsWith(QStringLiteral("_d")) ||
					 table->getName().endsWith(QStringLiteral("_e")));
}

bool Mdm::isLanguageExtension(Table *table)
{
	return table && table->getName().endsWith(QStringLiteral("_l"));
}

const QStringList &Mdm::catalogColumns(Table *table)
{
	static const QStringList dictionary {"name", "description", "ordinal", "activeFlag"},
							 enumeration {"label", "code", "description"}, none;
	if(!isDictionary(table))
		return none;
	return table->getName().endsWith("_e") ? enumeration : dictionary;
}

bool Mdm::isAuditColumn(const QString &name)
{
	return name == "stdusr_created" || name == "stdusr_changed" || name == "createdDati" || name == "changedDati" ||
		name == "created_dati" || name == "changed_dati";
}

bool Mdm::isAuditForeignKey(Constraint *key)
{
	return key && key->getConstraintType() == ConstraintType::ForeignKey &&
		   key->getColumnCount(Constraint::SourceCols) == 1 &&
		   isAuditColumn(key->getColumn(0, Constraint::SourceCols)->getName());
}

const QStringList &Mdm::effectivityColumns()
{
	static const QStringList names {"effectiveDate", "expiryDate", "effectiveDati", "expiryDati", "lastExpiryDate", "lastExpiryDati"};
	return names;
}

bool Mdm::hasOnlyCatalogColumns(Table *table)
{
	const auto catalog = describe(table);
	const auto &standard = catalogColumns(table);
	if(!catalog || standard.isEmpty() || !table->getColumn(standard.front()))
		return false;
	const bool dictionary = table->getName().endsWith("_d");
	const auto &columns = *table->getObjectList(ObjectType::Column);
	return std::all_of(columns.begin(), columns.end(), [&](auto *column) {
		const auto name = column->getName();
		return column == catalog->key || standard.contains(name) ||
				(dictionary && (isAuditColumn(name) || effectivityColumns().contains(name)));
	});
}

bool Mdm::putPrimaryKeyFirst(Table *table, Column *key)
{
	const auto index = table->getObjectIndex(key);
	if(index <= 0 || key->isAddedByRelationship())
		return false;
	// PhysicalTable moves the second object to the front when the first index is past the end.
	table->swapObjectsIndexes(ObjectType::Column, table->getColumnCount(), index);
	table->resetHashCode();
	return true;
}

bool Mdm::applyColumnOrder(Table *table, const QStringList &names, bool keep_audit_slots)
{
	const auto module = describe(table);
	auto *key = module ? module->key : translationOwner(table) ?
		table->getPrimaryKey()->getColumn(0, Constraint::SourceCols) : nullptr;
	const bool managed_key = key && !isExternal(table) && !key->isAddedByRelationship();
	bool reordered = managed_key && putPrimaryKeyFirst(table, key);
	// Native relationship columns stay in their slots.
	QList<unsigned> column_positions;
	for(unsigned i = 0; i < table->getColumnCount(); ++i)
		if((!managed_key || table->getColumn(i) != key) && !table->getColumn(i)->isAddedByRelationship() &&
				(!keep_audit_slots || !isAuditColumn(table->getColumn(i)->getName())))
			column_positions.append(i);
	qsizetype slot = 0;
	for(const auto &name : names)
	{
		auto *column = table->getColumn(name);
		if(!column || (managed_key && column == key) || column->isAddedByRelationship() ||
		   (keep_audit_slots && isAuditColumn(name)) || slot >= column_positions.size())
			continue;
		const auto current = static_cast<unsigned>(table->getObjectIndex(column));
		const auto expected = column_positions.at(slot++);
		if(current != expected)
		{
			table->swapObjectsIndexes(ObjectType::Column, expected, current);
			reordered = true;
		}
	}
	if(reordered)
	{
		table->resetHashCode();
		table->setModified(true);
	}
	return reordered;
}

QString Mdm::translationTableName(const QString &owner_name)
{
	static const QRegularExpression purpose_suffix(QStringLiteral("_[der]$"));
	return QString(owner_name).remove(purpose_suffix) + QStringLiteral("_l");
}

Table *Mdm::translationOwner(Table *table)
{
	if(!table || !table->getName().endsWith(QStringLiteral("_l")) || !table->getPrimaryKey() ||
			table->getPrimaryKey()->getColumnCount(Constraint::SourceCols) != 1)
		return nullptr;

	auto *primary = table->getPrimaryKey()->getColumn(0, Constraint::SourceCols);
	std::vector<Constraint *> keys;
	table->getForeignKeys(keys);
	for(auto *key : keys)
	{
		auto *owner = dynamic_cast<Table *>(key->getReferencedTable());
		const auto module = describe(owner);
		if(!module || isNamespace(owner) || owner->getSchema() != table->getSchema() ||
				table->getName() != translationTableName(owner->getName()) ||
				primary->getName() != module->fullMnemonic() + QStringLiteral("_l_") ||
				key->getColumnCount(Constraint::SourceCols) != 1 ||
				key->getColumnCount(Constraint::ReferencedCols) != 1)
			continue;
		if(key->getColumn(0, Constraint::SourceCols)->getName() == module->fullMnemonic() + QStringLiteral("__") &&
				key->getColumn(0, Constraint::ReferencedCols) == module->key)
			return owner;
	}
	return nullptr;
}

bool Mdm::canTranslate(Table *table)
{
	return !isExternal(table) && !isNamespace(table) && !isLanguageExtension(table) && describe(table).has_value();
}

Table *Mdm::languageExtensionOf(Table *table)
{
	if(!canTranslate(table))
		return nullptr;
	auto *model = dynamic_cast<DatabaseModel *>(table->getDatabase());
	if(!model || !table->getSchema())
		return nullptr;
	auto *extension = model->getTable(table->getSchema()->getName(true) + '.' +
									 BaseObject::formatName(translationTableName(table->getName())));
	return translationOwner(extension) == table ? extension : nullptr;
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
		if(isExternal(table))
			return nullptr;
	}
	return table;
}

QString Mdm::foreignKeyColumn(const QString &key, Kind kind, const QString &role)
{
	return key + (kind == Kind::Ownership ? QStringLiteral("_") : QString()) + role;
}

QString Mdm::foreignKeyConstraintName(const QString &source_mnemonic, const QString &column_name)
{
	const auto prefix = std::mismatch(source_mnemonic.cbegin(), source_mnemonic.cend(),
									 column_name.cbegin(), column_name.cend()).first - source_mnemonic.cbegin();
	const auto shared_mnemonics = prefix / 3;
	if(shared_mnemonics == 0)
		return source_mnemonic + '_' + column_name;

	const auto remaining_mnemonics = source_mnemonic.size() / 3 - shared_mnemonics;
	return source_mnemonic + QString::number(remaining_mnemonics) + column_name.mid(shared_mnemonics * 3);
}

QString Mdm::translationForeignKeyName(const QString &owner_mnemonic, const QString &column_name)
{
	return foreignKeyConstraintName(owner_mnemonic, column_name).insert(owner_mnemonic.size(), QStringLiteral("_l"));
}

QString Mdm::foreignKeyIndexName(const QString &constraint_name)
{
	return constraint_name + QStringLiteral("_f");
}

std::unique_ptr<Index> Mdm::makeForeignKeyIndex(const QString &name, Column *column)
{
	auto index = std::make_unique<Index>();
	index->setName(foreignKeyIndexName(name));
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

void Mdm::addTranslationOwnerKey(DatabaseModel *model, Table *extension, Table *owner, Column *column)
{
	const auto module = describe(owner).value();
	const auto name = translationForeignKeyName(module.fullMnemonic(), column->getName());
	const auto index_name = foreignKeyIndexName(name);
	auto *existing_index = extension->getIndex(index_name);
	if(name == extension->getName() || extension->getConstraint(name) ||
			index_name.size() > BaseObject::ObjectNameMaxLength ||
			(existing_index ? !isForeignKeyIndex(existing_index, column) :
			 relationNameExists(model, extension->getSchema(), index_name)))
		throw Exception(QCoreApplication::translate("MdmModuleForm",
			"The generated index name %1 is invalid or already in use in the schema.").arg(index_name),
			ErrorCode::AsgDuplicatedObject, PGM_FUNC, PGM_FILE, PGM_LINE);

	auto constraint = std::make_unique<Constraint>();
	constraint->setName(name);
	constraint->setConstraintType(ConstraintType::ForeignKey);
	constraint->setReferencedTable(owner);
	constraint->addColumn(column, Constraint::SourceCols);
	constraint->addColumn(module.key, Constraint::ReferencedCols);
	constraint->setActionType(ActionType(ActionType::Cascade), Constraint::DeleteAction);
	extension->addConstraint(constraint.get());
	constraint.release();

	if(!existing_index)
	{
		auto index = makeForeignKeyIndex(name, column);
		extension->addIndex(index.get());
		index.release();
	}
}

bool Mdm::isForeignKeyIndex(Index *index, Column *column)
{
	if(!index || index->isSQLDisabled() || index->getIndexingType() != IndexingType::Btree ||
	   !index->getPredicate().isEmpty() || index->getIndexAttribute(Index::Unique) ||
	   index->getIndexElementCount() != 1 || !index->getColumns().empty())
		return false;

	auto element = index->getIndexElement(0);
	return element.getColumn() == column && element.getExpression().isEmpty() &&
		   !element.getCollation() && !element.getOperatorClass() &&
		   (!element.isSortingEnabled() ||
		    (element.getSortingAttribute(Element::AscOrder) && !element.getSortingAttribute(Element::NullsFirst)));
}

Index *Mdm::foreignKeyIndex(Table *owner, Constraint *foreign_key)
{
	if(foreign_key->getColumnCount(Constraint::SourceCols) != 1)
		return nullptr;
	auto *index = owner->getIndex(foreignKeyIndexName(foreign_key->getName()));
	return isForeignKeyIndex(index, foreign_key->getColumn(0, Constraint::SourceCols)) ? index : nullptr;
}

void Mdm::recordLinkIntent(Column *column, bool outside_path, const QString &namespace_target)
{
	if(outside_path || !namespace_target.isEmpty())
		column->setAlias((outside_path ? QStringLiteral("@x:") : QStringLiteral("@m:")) + namespace_target);
	else if(column->getAlias().startsWith(QStringLiteral("@x:")) || column->getAlias().startsWith(QStringLiteral("@m:")))
		column->setAlias({});
}

std::optional<Mdm::Link> Mdm::describeLink(BaseRelationship *relationship)
{
	if(!relationship || relationship->getRelationshipType() != BaseRelationship::RelationshipFk)
		return {};
	return describeForeignKey(relationship->getReferenceForeignKey());
}

std::optional<Mdm::Link> Mdm::describeForeignKey(Constraint *fk)
{
	if(!fk || fk->getConstraintType() != ConstraintType::ForeignKey || fk->getColumnCount(Constraint::SourceCols) != 1 ||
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
	if(isAuditColumn(column->getName()))
		return {};
	const auto key_name = target_module->key->getName();
	if(!column->getName().startsWith(key_name))
		return {};

	QString role = column->getName().mid(key_name.size());
	const QString intent = column->getAlias();
	const bool direct_dictionary = source != target && !isExternal(target) && isDictionary(target) && source->getSchema() == target->getSchema() &&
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
	if(model && kind != Kind::Descriptive && (intent.startsWith(QStringLiteral("@m:")) || intent.startsWith(QStringLiteral("@x:"))))
	{
		auto *namespace_target = findModule(model, source->getSchema(), intent.mid(3));
		if(isNamespace(namespace_target) && physicalTarget(model, namespace_target) == target)
			graphical_target = namespace_target;
	}

	if(kind == Kind::Ownership && source != target && !isExternal(target) && !source_module->path.isEmpty())
	{
		if(model)
		{
			auto *parent = findModule(model, source->getSchema(), source_module->path);
			if(graphical_target == target && !intent.startsWith(QStringLiteral("@x:")) && physicalTarget(model, parent) == target)
				graphical_target = parent;
			in_path = parent == graphical_target && !intent.startsWith(QStringLiteral("@x:"));
		}
	}
	return Link {kind, role, column->isNotNull(), in_path, graphical_target};
}
