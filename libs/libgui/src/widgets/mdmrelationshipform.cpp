/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#include "mdmrelationshipform.h"
#include "mdmexternalform.h"
#include "mdmcolumnform.h"
#include "mdmstandardcolumns.h"
#include "mdmconstraints.h"
#include "baserelationship.h"
#include "databasemodel.h"
#include "index.h"
#include "operationlist.h"
#include "permission.h"
#include "relationshipview.h"
#include "sequence.h"
#include "tableview.h"
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QMessageBox>
#include <QRegularExpression>
#include <memory>
#include <stdexcept>

namespace
{

QString tr(const char *text)
{
	return QCoreApplication::translate("MdmRelationshipForm", text);
}

void require(bool valid, const QString &message)
{
	if(!valid)
		throw std::runtime_error(message.toUtf8().constData());
}

struct ModuleMove
{
	Table *table;
	Mdm::Module original;
	QString path;
	QString mnemonic;
	QString local_name;

	QString fullMnemonic() const { return path + mnemonic; }
};

using ModuleMoves = QHash<Table *, ModuleMove>;
using Renames = QHash<BaseObject *, QString>;

struct LinkIntent
{
	bool outside_path;
	QString namespace_target;
};

using LinkIntents = QHash<Column *, LinkIntent>;

QString fullMnemonic(Table *table, const ModuleMoves &moves)
{
	const auto move = moves.constFind(table);
	return move == moves.cend() ? Mdm::describe(table)->fullMnemonic() : move->fullMnemonic();
}

QString modulePath(Table *table, const ModuleMoves &moves)
{
	const auto move = moves.constFind(table);
	return move == moves.cend() ? Mdm::describe(table)->path : move->path;
}

Table *physicalTargetAfterMove(DatabaseModel *model, Table *table, const ModuleMoves &moves)
{
	while(Mdm::isNamespace(table))
	{
		const auto module = Mdm::describe(table);
		if(!module || table->getColumnCount() != 1)
			return nullptr;
		const auto path = modulePath(table, moves);
		auto *schema = table->getSchema();
		table = nullptr;
		for(auto *object : *model->getObjectList(ObjectType::Table))
		{
			auto *candidate = static_cast<Table *>(object);
			if(candidate->getSchema() == schema && !Mdm::isExternal(candidate) && Mdm::describe(candidate) && fullMnemonic(candidate, moves) == path)
			{
				table = candidate;
				break;
			}
		}
	}
	return table;
}

void planModulePath(DatabaseModel *model, Table *child, const QString &path, ModuleMoves &moves,
					const QString &new_mnemonic = {}, const QString &new_local_name = {})
{
	const auto module = Mdm::describe(child);
	const auto prefix = fullMnemonic(child, moves);
	const auto mnemonic = new_mnemonic.isEmpty() ? module->mnemonic : new_mnemonic;
	if(path == modulePath(child, moves) && path + mnemonic == prefix && new_local_name.isEmpty())
		return;

	require(!path.startsWith(prefix), tr("This change would make the module its own ancestor."));
	auto *schema = child->getSchema();
	ModuleMoves subtree;
	for(auto *object : *model->getObjectList(ObjectType::Table))
	{
		if(object->getSchema() != schema)
			continue;
		auto *table = static_cast<Table *>(object);
		const auto other = Mdm::describe(table);
		if(!other || Mdm::isExternal(table))
			continue;
		const auto old_path = modulePath(table, moves);
		if(table != child && !old_path.startsWith(prefix))
			continue;

		require(!table->isProtected() && !schema->isProtected(), tr("An affected module is protected."));
		const auto child_path = table == child ? path : path + mnemonic + old_path.mid(prefix.size());
		subtree.insert(table, {table, *other, child_path, table == child ? mnemonic : other->mnemonic,
							   table == child ? new_local_name : QString()});
	}
	for(auto it = subtree.cbegin(); it != subtree.cend(); ++it)
		moves.insert(it.key(), it.value());
}

void planModuleMove(DatabaseModel *model, Table *child, Table *parent, ModuleMoves &moves)
{
	require(!Mdm::isExternal(child) && !Mdm::isExternal(parent), tr("External tables have an independent path."));
	require(!parent || child->getSchema() == parent->getSchema(), tr("A structural parent must be in the same schema."));
	if(!parent && !Mdm::isNamespace(child))
		parent = Mdm::defaultRoot(model, child->getSchema());
	planModulePath(model, child, parent ? fullMnemonic(parent, moves) : QString(), moves);
}

void planNames(DatabaseModel *model, const ModuleMoves &moves, Constraint *rewired, Renames &names, LinkIntents &intents,
			   QHash<Constraint *, Table *> &retargeted, const QSet<Constraint *> &excluded = {})
{
	for(const auto &move : moves)
	{
		const auto old_full = move.original.fullMnemonic();
		const auto full = move.fullMnemonic();
		const auto key_name = full + '_';
		auto local_name = move.local_name;
		if(local_name.isEmpty())
			local_name = move.original.path.isEmpty() ? move.table->getName() :
						 move.table->getName().mid(move.original.path.size() + 1);
		names.insert(move.table, move.path.isEmpty() ? local_name : move.path + '_' + local_name);
		names.insert(move.original.key, key_name);
		names.insert(move.table->getPrimaryKey(), key_name);
		if(auto *sequence = move.original.key->getSequence(); sequence && sequence->getName() == old_full + "_s")
			names.insert(sequence, full + "_s");

		for(auto type : {ObjectType::Constraint, ObjectType::Index, ObjectType::Trigger})
		{
			for(auto *object : *move.table->getObjectList(type))
			{
				const auto name = object->getName();
				if(!name.startsWith(old_full + '_'))
					continue;
				if((type == ObjectType::Constraint &&
					(((name.endsWith("_e") || name.endsWith("_ae")) && static_cast<Constraint *>(object)->getConstraintType() == ConstraintType::Exclude) ||
					 ((name.endsWith("_u") || name.endsWith("_au")) && static_cast<Constraint *>(object)->getConstraintType() == ConstraintType::Unique))) ||
						(type == ObjectType::Index && name.endsWith("_i")) ||
						(type == ObjectType::Trigger && name.endsWith("_t")))
					names.insert(object, full + name.mid(old_full.size()));
			}
		}
		for(auto type : {ObjectType::Sequence, ObjectType::View, ObjectType::Function, ObjectType::Procedure})
			for(auto *object : *model->getObjectList(type))
				if(object->getSchema() == move.table->getSchema() && object->getName().startsWith(old_full + '_'))
					names.insert(object, full + object->getName().mid(old_full.size()));
	}

	for(auto *object : *model->getObjectList(ObjectType::Table))
	{
		auto *extension = static_cast<Table *>(object);
		auto *main_table = Mdm::translationOwner(extension);
		if(!main_table)
			continue;
		const auto original = Mdm::describe(main_table)->fullMnemonic();
		const auto full = fullMnemonic(main_table, moves);
		if(moves.contains(main_table))
		{
			names.insert(extension, Mdm::translationTableName(names.value(main_table)));
			auto *primary = extension->getPrimaryKey();
			auto *column = primary->getColumn(0, Constraint::SourceCols);
			names.insert(primary, full + "_l_");
			names.insert(column, full + "_l_");
			if(auto *sequence = column->getSequence(); sequence && sequence->getName() == original + "_l_s")
				names.insert(sequence, full + "_l_s");
			if(auto *trigger = extension->getObject(original + "_l_audit_t", ObjectType::Trigger))
				names.insert(trigger, full + "_l_audit_t");
			for(auto type : {ObjectType::Constraint, ObjectType::Index, ObjectType::Trigger})
			{
				for(auto *child : *extension->getObjectList(type))
				{
					const auto name = child->getName();
					if(name.startsWith(original + "_l_") && (name.endsWith("_u") || name.endsWith("_au") || name.endsWith("_i") || name.endsWith("_t")))
						names.insert(child, full + name.mid(original.size()));
				}
			}
		}
		std::vector<Constraint *> keys;
		extension->getForeignKeys(keys);
		for(auto *key : keys)
		{
			if(excluded.contains(key))
				continue;
			auto *target = dynamic_cast<Table *>(key->getReferencedTable());
			if((!moves.contains(main_table) && !moves.contains(target)) || key->getColumnCount(Constraint::SourceCols) != 1)
				continue;
			const auto target_module = Mdm::describe(target);
			if(!target_module)
				continue;
			auto *column = key->getColumn(0, Constraint::SourceCols);
			const auto prefix = target_module->fullMnemonic() + '_';
			if(!column->getName().startsWith(prefix))
				continue;
			const auto column_name = fullMnemonic(target, moves) + '_' + column->getName().mid(prefix.size());
			const auto constraint_name = Mdm::translationForeignKeyName(full, column_name);
			names.insert(column, column_name);
			names.insert(key, constraint_name);
			if(auto *index = Mdm::foreignKeyIndex(extension, key))
				names.insert(index, Mdm::foreignKeyIndexName(constraint_name));
		}
	}

	for(auto *object : *model->getObjectList(ObjectType::BaseRelationship))
	{
		auto *relationship = static_cast<BaseRelationship *>(object);
		auto *fk = relationship->getReferenceForeignKey();
		if(!fk || fk == rewired || excluded.contains(fk))
			continue;
		const auto link = Mdm::describeLink(relationship);
		if(!link)
			continue;
		auto *owner = static_cast<Table *>(fk->getParentTable());
		auto *target = static_cast<Table *>(fk->getReferencedTable());
		if(!moves.contains(owner) && !moves.contains(target) && !moves.contains(link->graphical_target))
			continue;

		auto *column = fk->getColumn(0, Constraint::SourceCols);
		if(link->graphical_target != target)
		{
			auto *future = physicalTargetAfterMove(model, link->graphical_target, moves);
			require(Mdm::describe(future).has_value(), tr("An affected namespace endpoint needs a data-bearing ancestor."));
			if(future != target)
			{
				require(!fk->isProtected() && !column->isProtected() && !owner->isProtected() &&
						!fk->isAddedByRelationship() && !column->isAddedByRelationship(), tr("An affected foreign key is protected."));
				auto key_type = Mdm::describe(future)->key->getType();
				const auto type = key_type.isSerialType() ? key_type.getAliasType() : key_type;
				require(column->getType().isExactTo(type), tr("An affected foreign key would need a different column type."));
				retargeted.insert(fk, future);
				target = future;
			}
		}
		const auto target_full = fullMnemonic(target, moves);
		const auto source_full = fullMnemonic(owner, moves);
		const auto fk_column = Mdm::foreignKeyColumn(target_full + '_', link->kind, link->role);
		const auto new_name = Mdm::foreignKeyConstraintName(source_full, fk_column);
		require(names.value(column, fk_column) == fk_column, tr("An affected key column is shared by incompatible constraints."));
		names.insert(column, fk_column);
		if(auto *index = Mdm::foreignKeyIndex(owner, fk))
			names.insert(index, Mdm::foreignKeyIndexName(new_name));
		names.insert(fk, new_name);

		const auto owner_path = modulePath(owner, moves);
		const auto graphical_full = fullMnemonic(link->graphical_target, moves);
		const bool outside = link->kind == Mdm::Kind::Ownership &&
					(!link->in_path || owner->getSchema() != link->graphical_target->getSchema() || owner_path != graphical_full);
		if(outside || link->graphical_target != target)
			intents.insert(column, {outside, link->graphical_target != target ? graphical_full : QString()});
	}
}

bool usesRelationName(BaseObject *object)
{
	if(object->getObjectType() == ObjectType::Trigger)
		return false;
	if(object->getObjectType() != ObjectType::Constraint)
		return true;
	const auto type = static_cast<Constraint *>(object)->getConstraintType().getTypeId();
	return type == ConstraintType::PrimaryKey || type == ConstraintType::Unique || type == ConstraintType::Exclude;
}

void validateNames(DatabaseModel *model, const ModuleMoves &moves, const Renames &names, const LinkIntents &intents,
				   const QSet<BaseObject *> &removed, const QHash<BaseObject *, Table *> &added)
{
	for(const auto &move : moves)
	{
		const auto name = Mdm::moduleName(names.value(move.table, move.table->getName()), move.path);
		for(auto *object : *model->getObjectList(ObjectType::Table))
		{
			auto *other = static_cast<Table *>(object);
			if(other == move.table || removed.contains(other) || other->getSchema() != move.table->getSchema() || !Mdm::describe(other))
				continue;
			require(move.fullMnemonic() != fullMnemonic(other, moves),
					tr("The new full mnemonic %1 is already in use.").arg(move.fullMnemonic()));
			const auto other_path = modulePath(other, moves);
			require(move.path != other_path || name != Mdm::moduleName(names.value(other, other->getName()), other_path),
					tr("The module name %1 is already in use in this namespace.").arg(name));
		}
	}

	for(auto it = intents.cbegin(); it != intents.cend(); ++it)
		require(!it.key()->isProtected() && !it.key()->getParentTable()->isProtected(), tr("An affected foreign key is protected."));

	for(auto it = names.cbegin(); it != names.cend(); ++it)
	{
		auto *object = it.key();
		const auto &name = it.value();
		auto *tab_obj = dynamic_cast<TableObject *>(object);
		auto *table = tab_obj ? tab_obj->getParentTable() : nullptr;
		if(added.contains(object))
			table = added.value(object);
		if(name != object->getName() || added.contains(object))
		{
			require(!object->isProtected() && (!table || !table->isProtected()), tr("An affected object is protected."));
			require(!tab_obj || !tab_obj->isAddedByRelationship(), tr("An affected object is managed by a native relationship."));
		}
		require(name.toUtf8().size() <= BaseObject::ObjectNameMaxLength && BaseObject::isValidName(name),
				tr("The generated PostgreSQL name is invalid or too long: %1").arg(name));
		const auto check_collision = [&](BaseObject *other) {
			if(other && other != object && !removed.contains(other))
				require(name != names.value(other, other->getName()), tr("The generated name %1 is already in use.").arg(name));
		};
		if(table)
		{
			const auto type = object->getObjectType();
			for(unsigned i = 0; i < table->getObjectCount(type); ++i)
				check_collision(table->getObject(i, type));
			for(auto other = added.cbegin(); other != added.cend(); ++other)
				if(other.value() == table && other.key()->getObjectType() == type)
					check_collision(other.key());
		}
		if(object->getObjectType() == ObjectType::Function || object->getObjectType() == ObjectType::Procedure)
		{
			const auto signature = object->getSignature();
			const auto args = signature.mid(signature.indexOf('('));
			for(auto type : {ObjectType::Function, ObjectType::Procedure})
				for(auto *other : *model->getObjectList(type))
				{
					const auto other_signature = other->getSignature();
					if(other != object && other->getSchema() == object->getSchema() &&
					   name == names.value(other, other->getName()) &&
					   args == other_signature.mid(other_signature.indexOf('(')))
						require(false, tr("The generated routine signature %1%2 is already in use.").arg(name, args));
				}
			continue;
		}
		if(object->getObjectType() == ObjectType::Column || !usesRelationName(object))
			continue;
		const auto *schema = table ? table->getSchema() : object->getSchema();
		for(auto type : {ObjectType::Table, ObjectType::View, ObjectType::ForeignTable, ObjectType::Sequence})
		{
			for(auto *relation : *model->getObjectList(type))
			{
				if(relation->getSchema() != schema)
					continue;
				check_collision(relation);
				if(type != ObjectType::Table && type != ObjectType::View)
					continue;
				auto *base = static_cast<BaseTable *>(relation);
				for(auto child_type : {ObjectType::Constraint, ObjectType::Index})
					for(unsigned i = 0; i < base->getObjectCount(child_type); ++i)
					{
						auto *child = base->getObject(i, child_type);
						if(usesRelationName(child))
							check_collision(child);
					}
			}
		}
	}
}

bool hasStructuralLink(DatabaseModel *model, Table *child, Mdm::Kind kind, BaseRelationship *excluded = nullptr)
{
	for(auto *object : *model->getObjectList(ObjectType::BaseRelationship))
	{
		auto *relationship = static_cast<BaseRelationship *>(object);
		if(relationship == excluded)
			continue;
		const auto link = Mdm::describeLink(relationship);
		if(!link || !link->in_path || link->kind != kind)
			continue;
		const auto endpoint = kind == Mdm::Kind::Ownership ? BaseRelationship::SrcTable : BaseRelationship::DstTable;
		if(relationship->getTable(endpoint) == child)
			return true;
	}
	return false;
}

struct ForeignKeyRemoval
{
	Column *column;
	Index *index;
	QSet<Constraint *> unique_keys;
	bool remove_column;

	QSet<BaseObject *> removedObjects(Constraint *foreign_key) const
	{
		QSet<BaseObject *> removed {foreign_key};
		if(index)
			removed.insert(index);
		if(remove_column)
		{
			removed.insert(column);
			for(auto *key : unique_keys)
				if(key->getColumnCount(Constraint::SourceCols) == 1)
					removed.insert(key);
		}
		return removed;
	}
};

ForeignKeyRemoval planForeignKeyRemoval(Table *owner, Constraint *fk)
{
	auto *column = fk->getColumn(0, Constraint::SourceCols);
	auto *index = Mdm::foreignKeyIndex(owner, fk);
	if(index && (index->isProtected() || index->isAddedByRelationship()))
		index = nullptr;
	QSet<Constraint *> unique_keys;
	for(auto *object : *owner->getObjectList(ObjectType::Constraint))
	{
		auto *key = static_cast<Constraint *>(object);
		if(key->getConstraintType() == ConstraintType::Unique && key->isColumnExists(column, Constraint::SourceCols) &&
				!key->isProtected() && !key->isAddedByRelationship())
			unique_keys.insert(key);
	}
	const auto references = column->getReferences();
	auto *effectivity = Mdm::standardEffectivityConstraint(owner);
	if(effectivity && (effectivity->isProtected() || effectivity->isAddedByRelationship()))
		effectivity = nullptr;
	const bool remove_column = !column->isProtected() && !column->isAddedByRelationship() &&
			std::all_of(references.cbegin(), references.cend(), [&](BaseObject *reference) {
				return reference == fk || reference == index || reference == effectivity || unique_keys.contains(dynamic_cast<Constraint *>(reference));
			});
	return {column, index, unique_keys, remove_column};
}

void removeForeignKey(OperationList *operations, Table *owner, Constraint *fk, const ForeignKeyRemoval &plan)
{
	const auto remove = [&](TableObject *object) {
		operations->registerObject(object, Operation::ObjRemoved, -1, owner);
		owner->removeObject(object);
	};
	remove(fk);
	Mdm::syncEffectivityConstraint(static_cast<DatabaseModel *>(owner->getDatabase()), operations, owner);
	if(plan.index)
		remove(plan.index);
	if(!plan.remove_column)
		return;
	for(auto *key : plan.unique_keys)
	{
		if(key->getColumnCount(Constraint::SourceCols) == 1)
			remove(key);
		else
		{
			operations->registerObject(key, Operation::ObjModified, -1, owner);
			key->removeColumn(plan.column->getName(), Constraint::SourceCols);
			key->updateDependencies();
		}
	}
	remove(plan.column);
}

void copyRoute(BaseRelationship *previous, BaseRelationship *next)
{
	if(!previous || !next || previous == next)
		return;
	next->setPoints(previous->getPoints());
	next->setSegmentShifts(previous->getSegmentShifts());
	next->setCustomColor(previous->getCustomColor());
	next->setLayers(previous->getLayers());
	next->setDiagramLayout(previous->getDiagramLayout());
	for(auto label : {BaseRelationship::SrcCardLabel, BaseRelationship::DstCardLabel, BaseRelationship::RelNameLabel})
		next->setLabelDistance(label, previous->getLabelDistance(label));
	next->setModified(true);
	if(auto *view = dynamic_cast<RelationshipView *>(next->getOverlyingObject()))
		view->invalidateRoute();
}

void applyPlannedNames(DatabaseModel *model, OperationList *operations, const Renames &names, const LinkIntents &intents,
					   const QHash<Constraint *, Table *> &retargeted, const QSet<BaseObject *> &removed, QSet<Table *> changed,
					   const QHash<Column *, PgSqlType> &types = {}, QSet<BaseObject *> modified = {})
{
	for(auto it = names.cbegin(); it != names.cend(); ++it)
		if(!removed.contains(it.key()) && it.key()->getName() != it.value())
			modified.insert(it.key());
	for(auto it = intents.cbegin(); it != intents.cend(); ++it)
		modified.insert(it.key());
	for(auto it = retargeted.cbegin(); it != retargeted.cend(); ++it)
		modified.insert(it.key());
	for(auto it = types.cbegin(); it != types.cend(); ++it)
		modified.insert(it.key());
	for(auto *object : modified)
	{
		auto *child = dynamic_cast<TableObject *>(object);
		auto *parent = child ? child->getParentTable() : nullptr;
		operations->registerObject(object, Operation::ObjModified, -1, parent);
		if(auto *table = dynamic_cast<Table *>(parent ? static_cast<BaseObject *>(parent) : object))
			changed.insert(table);
	}
	for(auto it = names.cbegin(); it != names.cend(); ++it)
		if(modified.contains(it.key()))
			it.key()->setName(it.value());
	for(auto it = types.cbegin(); it != types.cend(); ++it)
		it.key()->setType(it.value());
	for(auto it = intents.cbegin(); it != intents.cend(); ++it)
		Mdm::recordLinkIntent(it.key(), it->outside_path, it->namespace_target);
	QHash<Constraint *, BaseRelationship *> previous_routes;
	for(auto it = retargeted.cbegin(); it != retargeted.cend(); ++it)
	{
		auto *key = it.key();
		previous_routes.insert(key, model->getRelationship(key->getParentTable(), key->getReferencedTable(), key));
		auto *source_column = key->getColumn(0, Constraint::SourceCols);
		key->removeColumns();
		key->setReferencedTable(it.value());
		key->addColumn(source_column, Constraint::SourceCols);
		key->addColumn(Mdm::describe(it.value())->key, Constraint::ReferencedCols);
		key->updateDependencies();
	}
	for(auto *table : changed)
	{
		Mdm::syncEffectivityConstraint(model, operations, table);
		table->setCodeInvalidated(true);
		model->updateTableFKRelationships(table);
		model->updateViewsReferencingTable(table);
		table->setModified(true);
		static_cast<Schema *>(table->getSchema())->setModified(true);
	}
	for(auto it = previous_routes.cbegin(); it != previous_routes.cend(); ++it)
	{
		auto *key = it.key();
		copyRoute(it.value(), model->getRelationship(key->getParentTable(), key->getReferencedTable(), key));
	}
}

bool applyConnection(DatabaseModel *model, OperationList *operations, Mdm::Kind kind, Table *start, Table *end,
					 const QString &role, bool mandatory, bool outside_path, BaseRelationship *previous,
					 std::optional<Mdm::MembershipEnds> original_membership)
{
	using namespace Mdm;
	require(!model->isProtected(), tr("The model is protected."));
	require(start->getDatabase() == model && end->getDatabase() == model, tr("Both modules must belong to this model."));
	const auto starting = describe(start);
	const auto ending = describe(end);
	const bool membership = kind == Kind::Membership;
	const bool ownership = kind == Kind::Ownership;
	const bool descriptive = kind == Kind::Descriptive;
	const bool self_link = start == end;
	require(starting && ending && (!self_link || ownership), tr("Choose supported modules with MDM primary keys."));
	outside_path = ownership && (outside_path || self_link);
	if(isExternal(start) || isExternal(end))
		require((kind == Kind::Reference && !isExternal(start)) ||
				(ownership && outside_path && !isExternal(end)),
				tr("External tables can only be targets of Reference and Ownership outside path."));
	require(!membership || (!isLanguageExtension(start) && !isLanguageExtension(end)), tr("Module membership needs two modules."));
	require(!descriptive || isDictionary(end), tr("Descriptive needs a dictionary or enum as its structural child."));
	const auto old_link = previous ? describeLink(previous) : std::nullopt;
	auto *old_fk = old_link ? previous->getReferenceForeignKey() : nullptr;
	auto *old_column = old_fk ? old_fk->getColumn(0, Constraint::SourceCols) : nullptr;
	auto *old_owner = old_fk ? static_cast<Table *>(old_fk->getParentTable()) : nullptr;
	if(previous)
	{
		require(old_link && !previous->isProtected() && !old_fk->isProtected() && !old_column->isProtected() &&
				!old_owner->isProtected() && !old_fk->isAddedByRelationship() && !old_column->isAddedByRelationship(),
				tr("The relationship cannot be edited in the module diagram."));
		if(old_link->kind == kind && old_owner == (ownership ? end : start) && old_link->graphical_target == (ownership ? start : end) &&
				old_link->role == role && old_link->mandatory == mandatory && (!ownership || old_link->in_path != outside_path))
			return false;
	}

	ModuleMoves moves;
	if(membership || descriptive || (ownership && !outside_path))
	{
		require(start->getSchema() == end->getSchema(), tr("A structural parent must be in the same schema."));
		if(!ending->path.isEmpty() && ending->path != starting->fullMnemonic())
		{
			require(!descriptive || !hasStructuralLink(model, end, Kind::Descriptive, previous),
					tr("The catalog already has a Descriptive relationship to another parent. Remove that relationship manually before adding a new one."));
			auto *former_parent = findModule(model, end->getSchema(), ending->path);
			const bool replacing_membership = original_membership && original_membership->child == end;
			const bool inferred_membership = former_parent && !isExternal(former_parent) && !isDefaultRoot(former_parent) && !isLanguageExtension(former_parent) &&
					!hasStructuralLink(model, end, Kind::Ownership) && !hasStructuralLink(model, end, Kind::Descriptive);
			require(!inferred_membership || replacing_membership,
					tr("The module already has a membership parent. Reconnect that relationship to move it."));
		}
		planModuleMove(model, end, start, moves);
	}
	if(outside_path && !isExternal(start))
		require(start->getSchema() != end->getSchema() || ending->path != starting->fullMnemonic(),
				tr("Choose an endpoint outside the existing structural path."));
	if(original_membership && original_membership->child != end)
		planModuleMove(model, original_membership->child, nullptr, moves);
	if(old_link && old_link->in_path && (ownership || descriptive))
	{
		auto *old_child = ownership ? old_owner : static_cast<Table *>(old_fk->getReferencedTable());
		auto *former_parent = ownership ? old_link->graphical_target : old_owner;
		if(old_child != end && !isNamespace(former_parent) && !isNamespace(old_child) &&
				!hasStructuralLink(model, old_child, Kind::Ownership, previous) &&
				!hasStructuralLink(model, old_child, Kind::Descriptive, previous))
			planModuleMove(model, old_child, nullptr, moves);
	}

	Renames names;
	LinkIntents intents;
	QHash<Constraint *, Table *> retargeted;
	planNames(model, moves, old_fk, names, intents, retargeted);
	QSet<BaseObject *> removed;
	std::optional<ForeignKeyRemoval> removal;
	QHash<BaseObject *, Table *> added;
	std::unique_ptr<Column> new_column;
	std::unique_ptr<Constraint> new_fk;
	std::unique_ptr<Index> new_index;
	Table *owner = nullptr, *target = nullptr;
	Column *target_key = nullptr;
	PgSqlType target_type;
	if(!membership)
	{
		owner = ownership ? end : start;
		auto *graphical_target = ownership ? start : end;
		target = physicalTargetAfterMove(model, graphical_target, moves);
		const auto target_module = describe(target);
		require(!isNamespace(owner) && target_module, tr("The relationship needs a data-bearing FK owner and referenced table."));
		require(!owner->isProtected() && !owner->getSchema()->isProtected(), tr("The module containing the foreign key is protected."));
		if(kind == Kind::Reference && !isExternal(target) && isDictionary(target) && owner->getSchema() == target->getSchema())
			require(modulePath(target, moves) != fullMnemonic(owner, moves), tr("Use Descriptive for a dictionary or enum in the module's immediate path."));
		const bool same_owner = owner == old_owner;
		target_key = target_module->key;
		target_type = target_key->getType();
		if(target_type.isSerialType())
			target_type = target_type.getAliasType();
		const auto fk_name = foreignKeyColumn(fullMnemonic(target, moves) + '_', kind, role);
		const auto constraint_name = foreignKeyConstraintName(fullMnemonic(owner, moves), fk_name);
		const auto graphical_mnemonic = graphical_target == target ? QString() : fullMnemonic(graphical_target, moves);
		if(same_owner)
		{
			std::vector<Constraint *> keys;
			owner->getForeignKeys(keys, true);
			for(auto *key : keys)
				if(key != old_fk && key->isColumnExists(old_column, Constraint::SourceCols))
					require(old_column->getName() == fk_name && old_column->getType().isExactTo(target_type) && old_column->isNotNull() == mandatory,
							tr("Another foreign key uses the same column."));
			require((old_column->getType().isExactTo(target_type) && old_column->getName() == fk_name && mandatory) ||
					!owner->isConstraintRefColumn(old_column, ConstraintType::PrimaryKey),
					tr("The existing foreign key is part of the module's primary key."));
			names.insert(old_column, fk_name);
			names.insert(old_fk, constraint_name);
			if(auto *index = foreignKeyIndex(owner, old_fk))
				names.insert(index, Mdm::foreignKeyIndexName(constraint_name));
			else
				new_index = makeForeignKeyIndex(constraint_name, old_column);
			intents.insert(old_column, {outside_path, graphical_mnemonic});
		}
		else
		{
			if(old_fk)
			{
				removal = planForeignKeyRemoval(old_owner, old_fk);
				require(removal->remove_column, tr("Other objects use this foreign key column. Change the referencing module in the advanced editor."));
				removed = removal->removedObjects(old_fk);
			}
			new_column = std::make_unique<Column>();
			new_column->setType(target_type);
			new_column->setNotNull(mandatory);
			recordLinkIntent(new_column.get(), outside_path, graphical_mnemonic);
			new_fk = std::make_unique<Constraint>();
			if(old_fk)
			{
				*new_fk = *old_fk;
				new_fk->setParentTable(nullptr);
				new_fk->removeColumns();
			}
			new_fk->setConstraintType(ConstraintType::ForeignKey);
			new_fk->setReferencedTable(target);
			new_fk->addColumn(new_column.get(), Constraint::SourceCols);
			new_fk->addColumn(target_key, Constraint::ReferencedCols);
			new_index = makeForeignKeyIndex(constraint_name, new_column.get());
			if(ownership || (old_link && old_link->kind == Kind::Ownership))
				new_fk->setActionType(ActionType(ownership ? ActionType::Cascade : ActionType::NoAction), Constraint::DeleteAction);
			added.insert(new_column.get(), owner);
			added.insert(new_fk.get(), owner);
			names.insert(new_column.get(), fk_name);
			names.insert(new_fk.get(), constraint_name);
		}
		if(new_index)
		{
			added.insert(new_index.get(), owner);
			names.insert(new_index.get(), Mdm::foreignKeyIndexName(constraint_name));
		}
	}
	if(names.isEmpty() && intents.isEmpty())
		return false;
	validateNames(model, moves, names, intents, removed, added);

	const int initial_operation = operations->getCurrentIndex();
	QSet<Table *> changed_tables;
	if(owner)
		changed_tables.insert(owner);
	if(old_owner)
		changed_tables.insert(old_owner);
	QHash<Constraint *, BaseRelationship *> routes;
	for(auto it = retargeted.cbegin(); it != retargeted.cend(); ++it)
	{
		auto *fk = it.key();
		if(auto *relationship = model->getRelationship(fk->getParentTable(), fk->getReferencedTable(), fk))
			routes.insert(fk, relationship);
	}

	const bool start_chain = !operations->isOperationChainStarted();
	if(start_chain)
		operations->startOperationChain();
	try
	{
		if(removal)
			removeForeignKey(operations, old_owner, old_fk, *removal);
		QSet<BaseObject *> modified;
		for(auto it = names.cbegin(); it != names.cend(); ++it)
			if(!added.contains(it.key()) && (it.key()->getName() != it.value() || it.key() == old_column || it.key() == old_fk))
				modified.insert(it.key());
		for(auto it = intents.cbegin(); it != intents.cend(); ++it)
			modified.insert(it.key());
		for(auto it = retargeted.cbegin(); it != retargeted.cend(); ++it)
			modified.insert(it.key());
		for(auto *object : modified)
		{
			auto *table_object = dynamic_cast<TableObject *>(object);
			auto *parent_table = table_object ? table_object->getParentTable() : nullptr;
			operations->registerObject(object, Operation::ObjModified, -1, parent_table);
			if(auto *table = dynamic_cast<Table *>(parent_table ? static_cast<BaseObject *>(parent_table) : object))
				changed_tables.insert(table);
		}
		for(auto it = names.cbegin(); it != names.cend(); ++it)
			it.key()->setName(it.value());
		for(auto it = intents.cbegin(); it != intents.cend(); ++it)
			recordLinkIntent(it.key(), it->outside_path, it->namespace_target);
		for(auto it = retargeted.cbegin(); it != retargeted.cend(); ++it)
		{
			auto *fk = it.key();
			auto *column = fk->getColumn(0, Constraint::SourceCols);
			fk->removeColumns();
			fk->setReferencedTable(it.value());
			fk->addColumn(column, Constraint::SourceCols);
			fk->addColumn(it.value()->getPrimaryKey()->getColumn(0, Constraint::SourceCols), Constraint::ReferencedCols);
			fk->updateDependencies();
		}

		auto *active_fk = old_fk;
		if(new_fk)
		{
			owner->addColumn(new_column.get());
			operations->registerObject(new_column.release(), Operation::ObjCreated, -1, owner);
			owner->addConstraint(new_fk.get());
			active_fk = new_fk.release();
			operations->registerObject(active_fk, Operation::ObjCreated, -1, owner);
		}
		else if(old_fk)
		{
			old_column->setType(target_type);
			old_column->setNotNull(mandatory);
			old_fk->removeColumns();
			old_fk->setReferencedTable(target);
			old_fk->addColumn(old_column, Constraint::SourceCols);
			old_fk->addColumn(target_key, Constraint::ReferencedCols);
			if(old_link->kind != kind && (ownership || old_link->kind == Kind::Ownership))
				old_fk->setActionType(ActionType(ownership ? ActionType::Cascade : ActionType::NoAction), Constraint::DeleteAction);
			old_fk->updateDependencies();
		}
		if(new_index)
		{
			owner->addIndex(new_index.get());
			operations->registerObject(new_index.release(), Operation::ObjCreated, -1, owner);
		}
		for(auto *table : changed_tables)
		{
			syncEffectivityConstraint(model, operations, table);
			table->setCodeInvalidated(true);
			model->updateTableFKRelationships(table);
			model->updateViewsReferencingTable(table);
			table->setModified(true);
			static_cast<Schema *>(table->getSchema())->setModified(true);
		}
		if(active_fk)
		{
			auto *relationship = model->getRelationship(owner, target, active_fk);
			if(relationship)
			{
				relationship->setMandatoryTable(BaseRelationship::DstTable, mandatory);
				if(previous)
					copyRoute(previous, relationship);
			}
		}
		for(auto it = routes.cbegin(); it != routes.cend(); ++it)
		{
			auto *fk = it.key();
			copyRoute(it.value(), model->getRelationship(fk->getParentTable(), fk->getReferencedTable(), fk));
		}
		if(start_chain)
			operations->finishOperationChain();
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
			operations->finishOperationChain();
		}
		throw;
	}
	return true;
}

}

bool Mdm::applyModuleConnection(DatabaseModel *model, OperationList *operations, Kind kind, Table *start, Table *end,
								 const QString &label, bool mandatory, bool outside_path, BaseRelationship *previous,
								 std::optional<MembershipEnds> membership)
{
	require(start && end, tr("Choose supported modules with MDM primary keys."));
	static const QRegularExpression role_pattern(QStringLiteral("^[a-z][A-Za-z0-9]*$"));
	const auto role = label.trimmed();
	require(role.isEmpty() || role_pattern.match(role).hasMatch(), tr("Use camelCase without underscores for the label."));
	return applyConnection(model, operations, kind, start, end, role, mandatory, outside_path, previous, membership);
}

bool Mdm::connectModules(QWidget *parent, DatabaseModel *model, OperationList *operations, Kind kind,
						 Table *start, Table *end, BaseRelationship *replaced,
						 std::optional<MembershipEnds> original_membership, bool outside_path_selected)
{
	if(kind == Kind::Membership)
	{
		try
		{
			return applyModuleConnection(model, operations, kind, start, end, {}, false, false, nullptr, original_membership);
		}
		catch(const std::runtime_error &failure)
		{
			QMessageBox::warning(parent, tr("Module membership"), QString::fromUtf8(failure.what()));
		}
		catch(Exception &failure)
		{
			QMessageBox::warning(parent, tr("Module membership"), failure.getErrorMessage());
		}
		return false;
	}

	const auto link = replaced ? describeLink(replaced) : std::nullopt;
	const bool ownership = kind == Kind::Ownership;
	const bool self_link = ownership && start == end;
	QDialog form(parent);
	form.setObjectName(QStringLiteral("mdm_relationship_form"));
	const QStringList titles {tr("Module membership"), tr("Ownership"), tr("Descriptive"), tr("Reference")};
	if(ownership && (outside_path_selected || self_link))
		form.setWindowTitle(tr("Ownership outside path"));
	else
		form.setWindowTitle(titles.at(static_cast<int>(kind)));
	QFormLayout layout(&form);
	QLabel source(start->getSignature()), target(end->getSignature()), error;
	for(auto *label : {&source, &target, &error})
		label->setTextFormat(Qt::PlainText);
	error.setWordWrap(true);
	error.setObjectName(QStringLiteral("mdm_form_error"));
	layout.addRow(tr("Starting module"), &source);
	layout.addRow(tr("Ending module"), &target);
	QCheckBox mandatory(tr("Mandatory"));
	mandatory.setObjectName(QStringLiteral("mdm_mandatory"));
	mandatory.setChecked(link ? link->mandatory : (ownership || kind == Kind::Descriptive));
	layout.addRow(&mandatory);
	QLineEdit role(link ? link->role : QString());
	role.setObjectName(QStringLiteral("mdm_relationship_role"));
	layout.addRow(tr("Label"), &role);
	QCheckBox outside_path(tr("Outside path"));
	outside_path.setObjectName(QStringLiteral("mdm_outside_path"));
	if(ownership)
	{
		outside_path.setChecked(outside_path_selected || self_link || (link && !link->in_path));
		outside_path.setEnabled(!outside_path_selected && !self_link && !original_membership);
		layout.addRow(&outside_path);
	}
	layout.addRow(&error);
	QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
	layout.addRow(&buttons);
	QObject::connect(&buttons, &QDialogButtonBox::rejected, &form, &QDialog::reject);
	bool changed = false;
	QObject::connect(&buttons, &QDialogButtonBox::accepted, &form, [&]() {
		try
		{
			changed = applyModuleConnection(model, operations, kind, start, end, role.text(), mandatory.isChecked(),
											outside_path.isChecked(), replaced, ownership ? original_membership : std::nullopt);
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
	return form.exec() == QDialog::Accepted && changed;
}

bool Mdm::changeModuleRelationshipKind(DatabaseModel *model, OperationList *operations,
										BaseRelationship *relationship, Kind target_kind)
{
	const auto link = describeLink(relationship);
	if(!link || (link->kind != Kind::Ownership && link->kind != Kind::Reference) || link->kind == target_kind)
		return false;
	if(target_kind == Kind::Membership)
		return removeModuleRelationship(model, operations, relationship, true);
	if(target_kind != Kind::Ownership && target_kind != Kind::Reference)
		return false;

	auto *fk = relationship->getReferenceForeignKey();
	auto *source = static_cast<Table *>(fk->getParentTable());
	auto *target = link->graphical_target;
	if(target_kind == Kind::Reference)
		return applyConnection(model, operations, target_kind, source, target, link->role, link->mandatory,
							   false, relationship, {});

	auto *physical_target = static_cast<Table *>(fk->getReferencedTable());
	auto *namespace_parent = findModule(model, source->getSchema(), describe(source)->path);
	const bool structural = namespace_parent && !isExternal(namespace_parent) &&
			(target == namespace_parent || (target == physical_target && physicalTarget(model, namespace_parent) == physical_target));
	return applyConnection(model, operations, target_kind, structural ? namespace_parent : target, source,
						   link->role, link->mandatory, !structural, relationship, {});
}

bool Mdm::convertModuleRelationship(QWidget *parent, DatabaseModel *model, OperationList *operations,
									BaseRelationship *relationship, Kind target_kind)
{
	try
	{
		return changeModuleRelationshipKind(model, operations, relationship, target_kind);
	}
	catch(const std::runtime_error &failure)
	{
		QMessageBox::warning(parent, tr("Change relationship type"), QString::fromUtf8(failure.what()));
	}
	catch(Exception &failure)
	{
		QMessageBox::warning(parent, tr("Change relationship type"), failure.getErrorMessage());
	}
	return false;
}

bool Mdm::editRelationshipLabel(QWidget *parent, DatabaseModel *model, OperationList *operations, BaseRelationship *relationship)
{
	const auto link = describeLink(relationship);
	if(!link)
		return false;

	QDialog form(parent);
	form.setObjectName(QStringLiteral("mdm_relationship_label_form"));
	form.setWindowTitle(tr("Relationship label"));
	QFormLayout layout(&form);
	QLineEdit label(link->role);
	label.setObjectName(QStringLiteral("mdm_relationship_role"));
	layout.addRow(tr("Label"), &label);
	label.selectAll();
	QLabel error;
	error.setTextFormat(Qt::PlainText);
	error.setWordWrap(true);
	layout.addRow(&error);
	QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
	layout.addRow(&buttons);

	bool changed = false;
	QObject::connect(&buttons, &QDialogButtonBox::rejected, &form, &QDialog::reject);
	QObject::connect(&buttons, &QDialogButtonBox::accepted, &form, [&]() {
		const auto suffix = label.text().trimmed();
		if(suffix != link->role)
		{
			operations->startOperationChain();
			const auto message = setRelationshipSuffix(model, operations, relationship, suffix);
			operations->finishOperationChain();
			if(!message.isEmpty())
			{
				error.setText(message);
				return;
			}
			changed = true;
		}
		form.accept();
	});
	return form.exec() == QDialog::Accepted && changed;
}

QString Mdm::setRelationshipSuffix(DatabaseModel *model, OperationList *operations, BaseRelationship *relationship, const QString &suffix)
{
	try
	{
		const auto link = describeLink(relationship);
		if(!link || link->role == suffix)
			return {};
		static const QRegularExpression pattern(QStringLiteral("^[a-z][A-Za-z0-9]*$"));
		require(suffix.isEmpty() || pattern.match(suffix).hasMatch(), tr("Use camelCase without underscores for the label."));
		auto *fk = relationship->getReferenceForeignKey();
		auto *owner = static_cast<Table *>(fk->getParentTable());
		auto *target = static_cast<Table *>(fk->getReferencedTable());
		auto *column = fk->getColumn(0, Constraint::SourceCols);
		require(!model->isProtected() && !relationship->isProtected() && !owner->isProtected() &&
				!fk->isProtected() && !column->isProtected() && !column->isAddedByRelationship(),
				tr("This foreign key is protected."));
		std::vector<Constraint *> keys;
		owner->getForeignKeys(keys, true);
		for(auto *key : keys)
			if(key != fk && key->isColumnExists(column, Constraint::SourceCols))
				throw std::runtime_error(tr("Another foreign key uses the same column.").toUtf8().constData());
		const auto column_name = foreignKeyColumn(describe(target)->key->getName(), link->kind, suffix);
		const auto constraint_name = foreignKeyConstraintName(describe(owner)->fullMnemonic(), column_name);
		Renames names {{column, column_name}, {fk, constraint_name}};
		if(auto *index = foreignKeyIndex(owner, fk))
			names.insert(index, Mdm::foreignKeyIndexName(constraint_name));
		validateNames(model, {}, names, {}, {}, {});
		for(auto it = names.cbegin(); it != names.cend(); ++it)
			operations->registerObject(it.key(), Operation::ObjModified, -1, owner);
		for(auto it = names.cbegin(); it != names.cend(); ++it)
			it.key()->setName(it.value());
		owner->setModified(true);
		model->updateTableFKRelationships(owner);
		if(auto *view = dynamic_cast<RelationshipView *>(relationship->getOverlyingObject()))
			view->invalidateRoute();
	}
	catch(const std::runtime_error &failure)
	{
		return QString::fromUtf8(failure.what());
	}
	catch(Exception &failure)
	{
		return failure.getErrorMessage();
	}
	return {};
}

QString Mdm::setRelationshipMandatory(DatabaseModel *model, OperationList *operations, BaseRelationship *relationship, bool mandatory)
{
	const auto link = describeLink(relationship);
	if(!link || link->mandatory == mandatory)
		return {};
	auto *fk = relationship->getReferenceForeignKey();
	auto *owner = static_cast<Table *>(fk->getParentTable());
	auto *column = fk->getColumn(0, Constraint::SourceCols);
	if(model->isProtected() || relationship->isProtected() || owner->isProtected() || fk->isProtected() ||
			column->isProtected() || column->isAddedByRelationship())
		return tr("This foreign key is protected.");
	return setColumnMandatory(model, operations, column, mandatory);
}

QString Mdm::configureDefaultRoots(DatabaseModel *model, OperationList *operations, BaseObject *default_schema,
								   const std::vector<RootSetting> &settings)
{
	try
	{
		static const QRegularExpression names_pattern(QStringLiteral("^[a-z][A-Za-z0-9]*$"));
		static const QRegularExpression mnemonic_pattern(QStringLiteral("^[A-Za-z][A-Za-z0-9]{2}$"));
		QSet<QString> root_names, mnemonics;
		QHash<QString, const RootSetting *> retained;
		for(const auto &setting : settings)
		{
			require(names_pattern.match(setting.name).hasMatch() && setting.name.size() + 2 <= BaseObject::ObjectNameMaxLength &&
					mnemonic_pattern.match(setting.mnemonic).hasMatch(),
					tr("Enter a camelCase root module name and a three-character mnemonic beginning with a letter."));
			require(!root_names.contains(setting.name) && !mnemonics.contains(setting.mnemonic),
					tr("Root module names and mnemonics must each be unique."));
			root_names.insert(setting.name);
			mnemonics.insert(setting.mnemonic);
			if(!setting.previous_mnemonic.isEmpty())
				retained.insert(setting.previous_mnemonic, &setting);
		}

		const auto &tables = *model->getObjectList(ObjectType::Table);
		const bool assign_rootless = defaultRoots(model).empty() && !settings.empty();
		ModuleMoves moves;
		Renames names;
		QSet<BaseObject *> removed;
		QList<Table *> removed_roots;
		std::vector<std::unique_ptr<Table>> new_roots;
		const auto create_root = [&](BaseObject *schema, const RootSetting &setting) {
			require(schema && !schema->isProtected(), tr("Choose an editable default schema for the root modules."));
			new_roots.push_back(makeDefaultRoot(model, schema, setting.name, setting.mnemonic));
		};
		const auto rebase = [&](Table *table, const QString &path) {
			// Each root change describes an existing subtree. Plan against its original paths
			// so another edited root's new mnemonic cannot sweep that subtree up a second time.
			ModuleMoves subtree;
			planModulePath(model, table, path, subtree);
			for(auto it = subtree.cbegin(); it != subtree.cend(); ++it)
				moves.insert(it.key(), it.value());
		};

		if(!default_schema)
			default_schema = model->getObject(QStringLiteral("public"), ObjectType::Schema);
		for(const auto &setting : settings)
			if(setting.previous_mnemonic.isEmpty())
				create_root(default_schema, setting);

		QSet<BaseObject *> first_root_schemas {default_schema};
		for(auto *object : tables)
		{
			auto *table = static_cast<Table *>(object);
			const auto module = describe(table);
			if(!module || isExternal(table))
				continue;
			auto *schema = table->getSchema();
			if(assign_rootless && module->path.isEmpty() && !isNamespace(table))
			{
				if(!first_root_schemas.contains(schema))
				{
					create_root(schema, settings.front());
					first_root_schemas.insert(schema);
				}
				rebase(table, settings.front().mnemonic);
			}
			if(!isDefaultRoot(table) || !module->path.isEmpty())
				continue;

			const auto *replacement = retained.value(module->mnemonic);
			if(replacement && replacement->mnemonic == module->mnemonic && replacement->name + "_m" == table->getName())
				continue;
			require(!table->isProtected() && !schema->isProtected(), tr("An affected schema or root module is protected."));
			if(replacement)
				moves.insert(table, {table, *module, {}, replacement->mnemonic, replacement->name + "_m"});
			else
			{
				require(table->getReferences().empty(), tr("An object references a root module."));
				removed_roots.append(table);
				removed.insert(table);
				for(auto type : {ObjectType::Constraint, ObjectType::Index})
					for(auto *child : *table->getObjectList(type))
						removed.insert(child);
			}
			const auto path = replacement ? replacement->mnemonic : QString();
			for(auto *child : tables)
			{
				auto *child_table = static_cast<Table *>(child);
				const auto child_module = child->getSchema() == schema ? describe(child_table) : std::nullopt;
				if(child_module && child_module->path == module->mnemonic)
					rebase(child_table, path);
			}
		}

		if(moves.isEmpty() && new_roots.empty() && removed_roots.isEmpty())
			return {};
		require(!model->isProtected(), tr("The model is protected."));
		LinkIntents intents;
		QHash<Constraint *, Table *> retargeted;
		planNames(model, moves, nullptr, names, intents, retargeted);
		for(const auto &root : new_roots)
		{
			const auto mnemonic = describe(root.get())->mnemonic;
			const auto name = moduleName(root->getName(), {});
			for(auto *object : tables)
			{
				auto *other = static_cast<Table *>(object);
				if(other->getSchema() == root->getSchema() && !removed.contains(other) && describe(other))
				{
					require(fullMnemonic(other, moves) != mnemonic,
							tr("The root mnemonic %1 is in use in schema %2.").arg(mnemonic, root->getSchema()->getName()));
					require(!modulePath(other, moves).isEmpty() || name != moduleName(names.value(other, other->getName()), {}),
							tr("The module name %1 is already in use in this namespace.").arg(name));
				}
			}
			names.insert(root.get(), root->getName());
			names.insert(root->getPrimaryKey(), root->getPrimaryKey()->getName());
		}
		validateNames(model, moves, names, intents, removed, {});

		const int initial_operation = operations->getCurrentIndex();
		operations->startOperationChain();
		try
		{
			for(auto *root : removed_roots)
			{
				const auto index = model->getObjectIndex(root);
				model->removeTable(root, index);
				operations->registerObject(root, Operation::ObjRemoved, index);
			}
			applyPlannedNames(model, operations, names, intents, retargeted, removed, {});
			for(auto &root : new_roots)
			{
				model->addTable(root.get());
				operations->registerObject(root.release(), Operation::ObjCreated);
			}
			operations->finishOperationChain();
		}
		catch(...)
		{
			operations->finishOperationChain();
			if(operations->getCurrentIndex() > initial_operation)
			{
				operations->undoOperation();
				operations->removeLastOperation();
			}
			throw;
		}
		if(const auto *selected = retained.value(lastRootMnemonic(model)))
			setLastRootMnemonic(model, selected->mnemonic);
		return {};
	}
	catch(const std::runtime_error &failure)
	{
		return QString::fromUtf8(failure.what());
	}
	catch(Exception &failure)
	{
		return failure.getErrorMessage();
	}
}

namespace
{

void removeModuleArtifact(DatabaseModel *model, OperationList *operations, Table *table)
{
	const auto belongs_to_table = [table](BaseObject *object) {
		auto *child = dynamic_cast<TableObject *>(object);
		return object == table || (child && child->getParentTable() == table);
	};
	auto *key = table->getPrimaryKey()->getColumn(0, Constraint::SourceCols);
	std::vector<Sequence *> sequences;
	for(auto *object : *model->getObjectList(ObjectType::Sequence))
	{
		auto *sequence = static_cast<Sequence *>(object);
		const bool owned = sequence->getOwnerColumn() && belongs_to_table(sequence->getOwnerColumn());
		const bool dedicated = !sequence->getOwnerColumn() && key->getSequence() == sequence &&
							   sequence->getName() == key->getName() + 's';
		if(!owned && !dedicated)
			continue;
		const auto references = sequence->getReferences();
		const auto external = std::find_if(references.begin(), references.end(), [&](BaseObject *reference) {
			return !belongs_to_table(reference) && !dynamic_cast<Permission *>(reference);
		});
		if(external != references.end())
		{
			require(!owned, tr("Sequence %1 is used by %2. Remove that dependency first.").arg(sequence->getName(), (*external)->getName()));
			continue;
		}
		require(!sequence->isProtected() && !sequence->isSystemObject(),
				tr("The owned sequence %1 is protected.").arg(sequence->getName()));
		sequences.push_back(sequence);
	}

	std::vector<Permission *> permissions;
	for(auto *object : *model->getObjectList(ObjectType::Permission))
	{
		auto *permission = static_cast<Permission *>(object);
		auto *sequence = dynamic_cast<Sequence *>(permission->getObject());
		if(belongs_to_table(permission->getObject()) || (sequence && std::find(sequences.begin(), sequences.end(), sequence) != sequences.end()))
		{
			require(!permission->isProtected(), tr("An associated permission is protected."));
			permissions.push_back(permission);
		}
	}
	const auto remove = [&](BaseObject *object) {
		const auto index = model->getObjectIndex(object);
		model->removeObject(object, index);
		operations->registerObject(object, Operation::ObjRemoved, index);
	};
	for(auto *permission : permissions)
		remove(permission);
	remove(table);
	for(auto *sequence : sequences)
		remove(sequence);
}

void rollBackRemoval(OperationList *operations, int initial_operation)
{
	operations->finishOperationChain();
	if(operations->getCurrentIndex() > initial_operation)
	{
		operations->undoOperation();
		operations->removeLastOperation();
		operations->finishOperationChain();
	}
}

}

bool Mdm::updateModuleIdentity(DatabaseModel *model, OperationList *operations, Table *table,
							   const ModuleIdentityUpdate &update)
{
	const auto module = describe(table);
	require(module && !model->isProtected() && !table->isProtected() && !table->getSchema()->isProtected() &&
			!isExternal(table) && !isDefaultRoot(table) && !isLanguageExtension(table),
			tr("The module is unavailable or protected."));
	const auto local = module->path.isEmpty() ? table->getName() : table->getName().mid(module->path.size() + 1);
	static const QRegularExpression purpose_suffix(QStringLiteral("_[derm]$"));
	const auto suffix = purpose_suffix.match(local).captured();
	const auto original_name = local.chopped(suffix.size());
	const auto new_name = update.name.value_or(original_name).trimmed();
	const auto input_mnemonic = update.mnemonic.value_or(module->mnemonic).trimmed();
	const auto new_mnemonic = input_mnemonic == module->mnemonic ? input_mnemonic : input_mnemonic.toLower();
	const auto path = update.path.value_or(module->path);
	const auto description = update.description.value_or(table->getDiagramDescription());
	const auto kind = standardColumnKind(table);
	if(update.kind && update.kind != kind)
		require((kind == TableKind::Business && update.kind == TableKind::Register) ||
				(kind == TableKind::Register && update.kind == TableKind::Business),
				tr("Only Business and Register modules can change between these two types."));
	const auto new_suffix = update.kind ? tableSuffix(*update.kind) : suffix;
	if(new_name == original_name && new_mnemonic == module->mnemonic && path == module->path && new_suffix == suffix)
	{
		if(description == table->getDiagramDescription())
			return false;
		operations->registerObject(table, Operation::ObjModified);
		table->setDiagramDescription(description);
		return true;
	}
	static const QRegularExpression name_pattern(QStringLiteral("^[a-z][A-Za-z0-9]*$"));
	static const QRegularExpression mnemonic_pattern(QStringLiteral("^[a-z][a-z0-9]{2}$"));
	require(new_name == original_name || name_pattern.match(new_name).hasMatch(),
			tr("Use camelCase without underscores for the module name."));
	require(new_mnemonic == module->mnemonic || mnemonic_pattern.match(new_mnemonic).hasMatch(),
			tr("Enter a three-character mnemonic beginning with a letter."));
	const auto new_local = new_name + new_suffix;
	ModuleMoves moves;
	Renames names;
	LinkIntents intents;
	QHash<Constraint *, Table *> retargeted;
	std::unique_ptr<Table> new_root;
	if(path != module->path && !path.isEmpty())
	{
		auto *root = defaultRoot(model, nullptr, path);
		require(root, tr("The selected root module is unavailable."));
		new_root = makeRootMirror(model, table->getSchema(), root);
	}
	if(new_mnemonic != module->mnemonic || path != module->path)
	{
		planModulePath(model, table, path, moves, new_mnemonic, new_local);
		planNames(model, moves, nullptr, names, intents, retargeted);
	}
	else
	{
		moves.insert(table, {table, *module, path, new_mnemonic, new_local});
		const auto physical_name = module->path.isEmpty() ? new_local : module->path + '_' + new_local;
		names.insert(table, physical_name);
		if(auto *extension = languageExtensionOf(table))
			names.insert(extension, translationTableName(physical_name));
	}
	validateNames(model, moves, names, intents, {}, {});
	const int initial_operation = operations->getCurrentIndex();
	operations->startOperationChain(true);
	try
	{
		if(new_root)
		{
			model->addTable(new_root.get());
			operations->registerObject(new_root.release(), Operation::ObjCreated);
		}
		if(description != table->getDiagramDescription())
		{
			operations->registerObject(table, Operation::ObjModified);
			table->setDiagramDescription(description);
		}
		applyPlannedNames(model, operations, names, intents, retargeted, {}, {});
		operations->finishOperationChain();
	}
	catch(...)
	{
		rollBackRemoval(operations, initial_operation);
		throw;
	}
	return true;
}

bool Mdm::editModuleIdentity(QWidget *parent, DatabaseModel *model, OperationList *operations, Table *table)
{
	const auto module = describe(table);
	if(!module || model->isProtected() || table->isProtected() || table->getSchema()->isProtected() ||
			isExternal(table) || isDefaultRoot(table) || isLanguageExtension(table))
		return false;

	const auto local = module->path.isEmpty() ? table->getName() : table->getName().mid(module->path.size() + 1);
	static const QRegularExpression purpose_suffix(QStringLiteral("_[derm]$"));
	const auto suffix = purpose_suffix.match(local).captured();
	const auto original_name = local.chopped(suffix.size());
	QDialog form(parent);
	form.setObjectName(QStringLiteral("mdm_module_identity_form"));
	form.setWindowTitle(tr("Edit module"));
	QFormLayout layout(&form);
	QLineEdit name(original_name), mnemonic(module->mnemonic);
	QPlainTextEdit description(table->getDiagramDescription());
	description.setObjectName(QStringLiteral("mdm_table_description"));
	description.setMaximumHeight(64);
	name.setObjectName(QStringLiteral("mdm_identity_name"));
	mnemonic.setObjectName(QStringLiteral("mdm_identity_mnemonic"));
	name.setMaxLength(BaseObject::ObjectNameMaxLength);
	mnemonic.setMaxLength(3);
	layout.addRow(tr("Module name"), &name);
	layout.addRow(tr("Mnemonic"), &mnemonic);
	QComboBox kind_choice;
	kind_choice.setObjectName(QStringLiteral("mdm_identity_kind"));
	const auto kind = standardColumnKind(table);
	const bool can_change_kind = kind == TableKind::Business || kind == TableKind::Register;
	if(can_change_kind)
	{
		kind_choice.addItem(tr("Business"), static_cast<int>(TableKind::Business));
		kind_choice.addItem(tr("Register"), static_cast<int>(TableKind::Register));
		kind_choice.setCurrentIndex(kind_choice.findData(static_cast<int>(*kind)));
		layout.addRow(tr("Module type"), &kind_choice);
	}
	layout.addRow(tr("Description"), &description);
	QComboBox root_choice;
	root_choice.setObjectName(QStringLiteral("mdm_identity_root"));
	const auto roots = defaultRoots(model);
	const bool can_change_root = !isNamespace(table) && !roots.empty() &&
			(module->path.isEmpty() || defaultRoot(model, table->getSchema(), module->path));
	if(can_change_root)
	{
		root_choice.addItem(tr("No root module"), QStringLiteral(""));
		for(auto *root : roots)
		{
			const auto mnemonic = describe(root)->mnemonic;
			root_choice.addItem(QStringLiteral("%1 (%2)").arg(root->getName().chopped(2), mnemonic), mnemonic);
		}
		root_choice.setCurrentIndex(root_choice.findData(module->path));
		layout.addRow(tr("Root module"), &root_choice);
	}
	QLabel error;
	error.setTextFormat(Qt::PlainText);
	error.setWordWrap(true);
	layout.addRow(&error);
	QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
	layout.addRow(&buttons);
	name.selectAll();
	name.setFocus();
	bool changed = false;
	QObject::connect(&buttons, &QDialogButtonBox::rejected, &form, &QDialog::reject);
	QObject::connect(&buttons, &QDialogButtonBox::accepted, &form, [&]() {
		ModuleIdentityUpdate update;
		update.name = name.text();
		update.mnemonic = mnemonic.text();
		update.description = description.toPlainText();
		if(can_change_root)
			update.path = root_choice.currentData().toString();
		if(can_change_kind)
			update.kind = static_cast<TableKind>(kind_choice.currentData().toInt());
		try
		{
			changed = updateModuleIdentity(model, operations, table, update);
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
	return form.exec() == QDialog::Accepted && changed;
}

void Mdm::applyProjectedModuleIdentity(DatabaseModel *model, Table *table, const QString &name, const QString &full_id,
									   OperationList *operations)
{
	const auto previous = describe(table);
	require(previous.has_value() && full_id.size() >= 3, tr("The projected module identifier is invalid."));
	const auto path = full_id.chopped(3);
	const auto local = path.isEmpty() ? name : name.mid(path.size() + 1);
	ModuleMoves moves;
	Renames names;
	LinkIntents intents;
	QHash<Constraint *, Table *> retargeted;
	planModulePath(model, table, path, moves, full_id.right(3), local);
	planNames(model, moves, nullptr, names, intents, retargeted);
	validateNames(model, moves, names, intents, {}, {});
	OperationList temporary_history(model);
	applyPlannedNames(model, operations ? operations : &temporary_history, names, intents, retargeted, {}, {});
}

QString Mdm::applyExternalEdit(DatabaseModel *model, OperationList *operations, Table *table,
								const ExternalIdentity &identity, const QString &description, const QString &key_description,
								const std::optional<QString> &source_file, const std::optional<QString> &source_table)
{
	const int initial_operation = operations->getCurrentIndex();
	try
	{
		const auto module = describe(table);
		require(isExternal(table) && module && table->getDatabase() == model && !model->isProtected() &&
				!table->isProtected() && !table->getSchema()->isProtected(), tr("This External table is unavailable or protected."));
		const auto invalid = identity.error();
		require(invalid.isEmpty(), invalid);
		auto *key = module->key;
		const PgSqlType type(primaryKeyType(identity.kind));
		const bool change_type = !key->getType().isExactTo(type);
		const bool change_definition = change_type || table->getName() != identity.tableName() ||
									   key->getName() != identity.keyName();
		const auto &current_source = *table->getDiagramLayout().external_table;
		auto source = current_source;
		if(source_file && !source_file->isEmpty())
			source = {*source_file, source_table.value_or(table->getSchema()->getName(true) + '.' + BaseObject::formatName(identity.tableName()))};
		else if(change_definition || source_file)
			source = {};
		const bool change_source = source.source_file != current_source.source_file || source.source_table != current_source.source_table;
		const bool change_description = table->getDiagramDescription() != description;
		const bool change_key_description = key->getDiagramDescription() != key_description;
		if(!change_definition && !change_source && !change_description && !change_key_description)
			return {};

		Renames names;
		LinkIntents intents;
		QHash<Constraint *, Table *> retargeted;
		QHash<Column *, PgSqlType> types;
		QSet<Table *> changed_tables;
		if(change_definition)
		{
			const ModuleMoves moves {{table, {table, *module, identity.path, identity.mnemonic, identity.name + tableSuffix(identity.kind)}}};
			planNames(model, moves, nullptr, names, intents, retargeted);
			validateNames(model, moves, names, intents, {}, {});
			if(change_type)
				types.insert(key, type);

			for(auto *reference : table->getReferences())
			{
				if(auto *native = dynamic_cast<Relationship *>(reference))
					require(native->getTable(BaseRelationship::SrcTable) != table && native->getTable(BaseRelationship::DstTable) != table,
							tr("A native relationship depends on the External table."));
				auto *fk = dynamic_cast<Constraint *>(reference);
				if(!fk || fk->getConstraintType() != ConstraintType::ForeignKey || fk->getReferencedTable() != table)
					continue;
				const auto link = describeForeignKey(fk);
				auto *owner = dynamic_cast<Table *>(fk->getParentTable());
				const bool translation_reference = owner && translationOwner(owner) &&
						fk->getColumnCount(Constraint::SourceCols) == 1 && fk->getColumnCount(Constraint::ReferencedCols) == 1 &&
						fk->getColumn(0, Constraint::ReferencedCols) == key;
				const bool supported_link = link && (link->kind == Kind::Reference || (link->kind == Kind::Ownership && !link->in_path));
				require(owner && !isExternal(owner) && names.contains(fk) && (supported_link || translation_reference),
						tr("The foreign key %1 is incompatible with this External edit.").arg(fk->getName()));
				auto *column = fk->getColumn(0, Constraint::SourceCols);
				require(foreignKeyIndex(owner, fk), tr("The foreign key %1 needs its dedicated index.").arg(fk->getName()));
				changed_tables.insert(owner);
				if(change_type && !column->getType().isExactTo(type))
				{
					require(!column->isProtected() && !fk->isProtected() && !owner->isProtected() &&
							!owner->getSchema()->isProtected() && !column->isAddedByRelationship() &&
							!owner->isConstraintRefColumn(column, ConstraintType::PrimaryKey) && !column->isIdentity() && !column->getSequence(),
							tr("The type of dependent column %1 cannot be changed.").arg(column->getSignature()));
					for(auto *other : column->getReferences())
						if(auto *other_fk = dynamic_cast<Constraint *>(other); other_fk && other_fk->getConstraintType() == ConstraintType::ForeignKey)
							require(other_fk->getReferencedTable() == table && other_fk->isColumnExists(column, Constraint::SourceCols),
									tr("Another foreign key uses the dependent column %1.").arg(column->getSignature()));
					types.insert(column, type);
				}
			}
		}

		operations->startOperationChain(true);
		try
		{
			QSet<BaseObject *> modified;
			if(change_definition || change_source || change_description)
				modified.insert(table);
			if(change_key_description)
				modified.insert(key);
			if(change_definition)
				applyPlannedNames(model, operations, names, intents, retargeted, {}, changed_tables, types, modified);
			else
				for(auto *object : modified)
					operations->registerObject(object, Operation::ObjModified, -1, object == key ? table : nullptr);

			if(change_source)
			{
				auto layout = table->getDiagramLayout();
				layout.external_table = source;
				table->setDiagramLayout(layout);
			}
			table->setDiagramDescription(description);
			key->setDiagramDescription(key_description);
			operations->finishOperationChain();
		}
		catch(...)
		{
			rollBackRemoval(operations, initial_operation);
			throw;
		}
		return {};
	}
	catch(const std::runtime_error &failure)
	{
		return QString::fromUtf8(failure.what());
	}
	catch(Exception &failure)
	{
		return failure.getErrorMessage();
	}
}

QString Mdm::removeModule(DatabaseModel *model, OperationList *operations, Table *table)
{
	try
	{
		const auto module = describe(table);
		const auto editable = [](BaseObject *object) { return !object->isProtected() && !object->isSystemObject(); };
		require(!model->isProtected() && module && table->getDatabase() == model && editable(table) &&
				!table->getSchema()->isProtected() && !isDefaultRoot(table), tr("The module is unavailable or protected."));

		const auto &links = *model->getObjectList(ObjectType::BaseRelationship);
		std::vector<Table *> modules {table};
		QSet<BaseTable *> tables_to_remove {table};
		QSet<QString> removed_paths;
		for(size_t i = 0; i < modules.size(); ++i)
		{
			auto *parent = modules[i];
			removed_paths.insert(describe(parent)->fullMnemonic());
			for(auto *object : links)
			{
				auto *relationship = static_cast<BaseRelationship *>(object);
				if(relationship->getTable(BaseRelationship::SrcTable) != parent)
					continue;
				const auto link = describeLink(relationship);
				if(!link || link->kind != Kind::Descriptive || tables_to_remove.contains(link->graphical_target))
					continue;
				auto *catalog = link->graphical_target;
				auto *view = dynamic_cast<TableView *>(catalog->getOverlyingObject());
				if(!view || !view->catalogParent() || view->catalogParent()->getUnderlyingObject() != parent)
					continue;
				require(editable(catalog), tr("A folded catalog is protected."));
				tables_to_remove.insert(catalog);
				modules.push_back(catalog);
			}
		}
		std::vector<Table *> artifacts;
		for(auto *module_table : modules)
		{
			if(auto *extension = languageExtensionOf(module_table))
			{
				require(editable(extension), tr("The language extension is unavailable or protected."));
				tables_to_remove.insert(extension);
				artifacts.push_back(extension);
			}
			artifacts.push_back(module_table);
		}
		const auto removed_table = [&](BaseTable *candidate) { return tables_to_remove.contains(candidate); };
		const auto attached = [&](BaseRelationship *relationship) {
			return removed_table(relationship->getTable(BaseRelationship::SrcTable)) ||
				   removed_table(relationship->getTable(BaseRelationship::DstTable));
		};
		QSet<BaseObject *> removed;
		for(auto *artifact : artifacts)
		{
			removed.insert(artifact);
			for(auto *object : artifact->getObjects())
				removed.insert(object);
		}
		std::vector<Relationship *> native_relationships;
		for(auto *object : *model->getObjectList(ObjectType::Relationship))
		{
			auto *relationship = static_cast<Relationship *>(object);
			if(attached(relationship))
			{
				require(editable(relationship), tr("An attached relationship is protected."));
				native_relationships.push_back(relationship);
				removed.insert(relationship);
			}
		}
		QSet<Constraint *> removed_keys;
		std::vector<std::pair<Constraint *, bool>> detached_keys;
		for(auto *object : links)
		{
			auto *relationship = static_cast<BaseRelationship *>(object);
			auto *fk = relationship->getReferenceForeignKey();
			if(!fk || removed_keys.contains(fk))
				continue;
			const auto link = describeLink(relationship);
			if(!attached(relationship) && (!link || !removed_table(link->graphical_target)))
				continue;
			require(editable(relationship), tr("An attached relationship is protected."));
			removed_keys.insert(fk);
			if(removed.contains(fk->getParentRelationship()))
				continue;
			auto *owner = static_cast<Table *>(fk->getParentTable());
			const bool owner_removed = removed_table(owner);
			// Outgoing keys disappear with their table. Drop links between two deleted
			// tables first so the tables can be removed and restored in either order.
			if(owner_removed && (!removed_table(fk->getReferencedTable()) || fk->getReferencedTable() == owner))
				continue;
			require(editable(owner) && !owner->getSchema()->isProtected() && editable(fk) &&
					!fk->isAddedByRelationship(), tr("An attached foreign key is protected."));
			const bool remove_generated_objects = !owner_removed && bool(link);
			detached_keys.emplace_back(fk, remove_generated_objects);
			if(remove_generated_objects)
				removed.unite(planForeignKeyRemoval(owner, fk).removedObjects(fk));
			else
				removed.insert(fk);
		}

		ModuleMoves moves;
		for(auto *object : *model->getObjectList(ObjectType::Table))
		{
			auto *child = static_cast<Table *>(object);
			if(removed_table(child) || child->getSchema() != table->getSchema())
				continue;
			const auto description = describe(child);
			if(description && !isExternal(child) && removed_paths.contains(description->path))
				planModuleMove(model, child, nullptr, moves);
		}
		Renames names;
		LinkIntents intents;
		QHash<Constraint *, Table *> retargeted;
		planNames(model, moves, nullptr, names, intents, retargeted, removed_keys);
		validateNames(model, moves, names, intents, removed, {});

		const int initial_operation = operations->getCurrentIndex();
		operations->startOperationChain();
		try
		{
			QSet<Table *> changed;
			for(const auto &[fk, managed] : detached_keys)
			{
				auto *owner = static_cast<Table *>(fk->getParentTable());
				const auto plan = managed ? planForeignKeyRemoval(owner, fk) : ForeignKeyRemoval {nullptr, nullptr, {}, false};
				removeForeignKey(operations, owner, fk, plan);
				changed.insert(owner);
			}
			for(auto *owner : changed)
				model->updateTableFKRelationships(owner);
			for(auto *relationship : native_relationships)
			{
				const auto index = model->getObjectIndex(relationship);
				model->removeRelationship(relationship, index);
				operations->registerObject(relationship, Operation::ObjRemoved, index);
			}
			for(auto *artifact : artifacts)
			{
				removeModuleArtifact(model, operations, artifact);
				changed.remove(artifact);
			}
			applyPlannedNames(model, operations, names, intents, retargeted, removed, changed);
			operations->finishOperationChain();
		}
		catch(...)
		{
			rollBackRemoval(operations, initial_operation);
			throw;
		}
		return {};
	}
	catch(const std::runtime_error &failure)
	{
		return QString::fromUtf8(failure.what());
	}
	catch(Exception &failure)
	{
		return failure.getErrorMessage();
	}
}

QString Mdm::removeLanguageExtension(DatabaseModel *model, OperationList *operations, Table *table)
{
	const auto initial_operation = operations->getCurrentIndex();
	try
	{
		auto *owner = translationOwner(table);
		require(!model->isProtected() && owner && table->getDatabase() == model &&
				!owner->isProtected() && !table->isProtected() && !table->isSystemObject() &&
				!table->getSchema()->isProtected(), tr("The language extension is unavailable or protected."));
		require(!operations->isOperationChainStarted(), tr("The model is already being edited."));
		operations->startOperationChain(true);
		try
		{
			removeModuleArtifact(model, operations, table);
			operations->finishOperationChain();
		}
		catch(...)
		{
			rollBackRemoval(operations, initial_operation);
			throw;
		}
		return {};
	}
	catch(const std::runtime_error &failure)
	{
		return QString::fromUtf8(failure.what());
	}
	catch(Exception &failure)
	{
		return failure.getErrorMessage();
	}
}

QString Mdm::removeFoldedCatalogLinks(DatabaseModel *model, OperationList *operations,
									 const std::vector<BaseRelationship *> &relationships, const std::vector<Column *> &columns)
{
	const auto editable = [](BaseObject *object) { return !object->isProtected() && !object->isSystemObject(); };
	try
	{
		require(!model->isProtected(), tr("The model is protected."));
		QSet<BaseObject *> selected_links;
		QSet<Table *> orphaned_catalogs;
		for(auto *relationship : relationships)
		{
			const auto link = describeLink(relationship);
			require(link && link->kind == Kind::Descriptive && relationship->getDatabase() == model,
					tr("The selected Descriptive relationship is no longer available."));
			auto *fk = relationship->getReferenceForeignKey();
			auto *owner = static_cast<Table *>(fk->getParentTable());
			auto *catalog = static_cast<Table *>(fk->getReferencedTable());
			require(catalog->getDiagramLayout().catalog_folded && editable(relationship) && editable(owner) &&
					!owner->getSchema()->isProtected() && editable(fk) && !fk->isAddedByRelationship(),
					tr("The folded Descriptive relationship is unavailable or protected."));
			selected_links.insert(relationship);
			selected_links.insert(fk);
			orphaned_catalogs.insert(catalog);
		}
		for(auto *object : *model->getObjectList(ObjectType::BaseRelationship))
		{
			auto *relationship = static_cast<BaseRelationship *>(object);
			auto *catalog = dynamic_cast<Table *>(relationship->getTable(BaseRelationship::DstTable));
			if(!orphaned_catalogs.contains(catalog) || selected_links.contains(relationship))
				continue;
			const auto link = describeLink(relationship);
			if(link && link->kind == Kind::Descriptive)
				orphaned_catalogs.remove(catalog);
		}

		const auto check_table = [&](Table *table, Table *extension) {
			require(editable(table) && !table->getSchema()->isProtected(),
					tr("Module %1 is protected.").arg(table->getName()));
			for(auto *object : table->getReferences())
			{
				if(selected_links.contains(object))
					continue;
				if(auto *permission = dynamic_cast<Permission *>(object); permission && permission->getObject() == table)
					continue;
				if(auto *link = dynamic_cast<BaseRelationship *>(object);
						link && link->getRelationshipType() == BaseRelationship::RelationshipFk &&
						(link->getTable(BaseRelationship::SrcTable) == table ||
						 (extension && link->getTable(BaseRelationship::SrcTable) == extension)))
					continue;
				if(auto *child = dynamic_cast<TableObject *>(object);
						child && extension && child->getParentTable() == extension)
					continue;
				require(false, tr("Module %1 is used by %2. Remove that dependency first.").arg(table->getName(), object->getName()));
			}
		};
		for(auto *catalog : orphaned_catalogs)
		{
			auto *extension = languageExtensionOf(catalog);
			check_table(catalog, extension);
			if(extension)
				check_table(extension, nullptr);
			const auto mnemonic = describe(catalog)->fullMnemonic();
			for(auto *object : *model->getObjectList(ObjectType::Table))
			{
				auto *table = static_cast<Table *>(object);
				if(table->getSchema() == catalog->getSchema())
				{
					const auto child = describe(table);
					require(!child || child->path != mnemonic,
							tr("Module %1 contains %2. Move or delete that module first.").arg(catalog->getName(), table->getName()));
				}
			}
		}
		for(auto *column : columns)
		{
			auto *owner = dynamic_cast<Table *>(column->getParentTable());
			require(owner && editable(owner) && editable(column) && !column->isAddedByRelationship() &&
					!owner->isPartitionKeyRefColumn(column) && column->getReferences().empty(),
					tr("Column %1 is protected or still used by another object.").arg(column->getName()));
		}

		const auto initial_operation = operations->getCurrentIndex();
		operations->startOperationChain();
		try
		{
			QSet<Table *> changed;
			for(auto *relationship : relationships)
			{
				auto *fk = relationship->getReferenceForeignKey();
				auto *owner = static_cast<Table *>(fk->getParentTable());
				removeForeignKey(operations, owner, fk, planForeignKeyRemoval(owner, fk));
				changed.insert(owner);
			}
			for(auto *column : columns)
			{
				auto *owner = static_cast<Table *>(column->getParentTable());
				operations->registerObject(column, Operation::ObjRemoved, -1, owner);
				owner->removeObject(column);
				model->removePermissions(column);
				changed.insert(owner);
			}
			applyPlannedNames(model, operations, {}, {}, {}, {}, changed);
			for(auto *catalog : orphaned_catalogs)
			{
				if(auto *extension = languageExtensionOf(catalog))
					removeModuleArtifact(model, operations, extension);
				removeModuleArtifact(model, operations, catalog);
			}
			operations->finishOperationChain();
		}
		catch(...)
		{
			rollBackRemoval(operations, initial_operation);
			throw;
		}
		return {};
	}
	catch(const std::runtime_error &failure)
	{
		return QString::fromUtf8(failure.what());
	}
	catch(Exception &failure)
	{
		return failure.getErrorMessage();
	}
}

bool Mdm::isModuleMembership(DatabaseModel *model, Table *parent, Table *child)
{
	const auto parent_module = describe(parent), child_module = describe(child);
	return parent_module && child_module && parent->getDatabase() == model && child->getDatabase() == model &&
		   parent->getSchema() == child->getSchema() && child_module->path == parent_module->fullMnemonic() &&
		   !isLanguageExtension(parent) && !isLanguageExtension(child) && !isExternal(parent) && !isExternal(child) &&
		   !hasStructuralLink(model, child, Kind::Ownership) && !hasStructuralLink(model, child, Kind::Descriptive);
}

bool Mdm::moveModule(DatabaseModel *model, OperationList *operations, Table *child, Table *parent)
{
	require(!model->isProtected() && describe(child) && child->getDatabase() == model &&
			!isLanguageExtension(child) && !isDefaultRoot(child) &&
			(!parent || (describe(parent) && parent->getDatabase() == model && !isLanguageExtension(parent))),
			tr("Choose supported modules with MDM primary keys."));
	ModuleMoves moves;
	planModuleMove(model, child, parent, moves);
	Renames names;
	LinkIntents intents;
	QHash<Constraint *, Table *> retargeted;
	planNames(model, moves, nullptr, names, intents, retargeted);
	validateNames(model, moves, names, intents, {}, {});
	if(moves.isEmpty())
		return false;
	const int initial_operation = operations->getCurrentIndex();
	operations->startOperationChain(true);
	try
	{
		applyPlannedNames(model, operations, names, intents, retargeted, {}, {});
		operations->finishOperationChain();
	}
	catch(...)
	{
		rollBackRemoval(operations, initial_operation);
		throw;
	}
	return true;
}

QString Mdm::disconnectModuleMembership(DatabaseModel *model, OperationList *operations, Table *parent, Table *child)
{
	try
	{
		require(isModuleMembership(model, parent, child), tr("This membership is no longer available."));
		if(!moveModule(model, operations, child, nullptr))
			return tr("A default root membership is managed in the diagram properties.");
		return {};
	}
	catch(const std::runtime_error &failure)
	{
		return QString::fromUtf8(failure.what());
	}
	catch(Exception &failure)
	{
		return failure.getErrorMessage();
	}
}

bool Mdm::removeModuleRelationship(DatabaseModel *model, OperationList *operations, BaseRelationship *relationship, bool keep_path)
{
	const auto link = describeLink(relationship);
	if(!link)
		return false;
	const int initial_operation = operations->getCurrentIndex();
	bool changing_model = false;
	try
	{
		auto *fk = relationship->getReferenceForeignKey();
		auto *owner = static_cast<Table *>(fk->getParentTable());
		require(!model->isProtected() && !relationship->isProtected() && !owner->isProtected() && !fk->isProtected() &&
				!fk->isAddedByRelationship(), tr("This foreign key is protected."));
		const auto removal = planForeignKeyRemoval(owner, fk);
		if(keep_path)
			require(removal.remove_column, tr("The foreign key column is protected or used by another object."));
		ModuleMoves moves;
		if(link->in_path && !keep_path)
		{
			auto *child = link->kind == Kind::Ownership ? owner : static_cast<Table *>(fk->getReferencedTable());
			if(!hasStructuralLink(model, child, Kind::Ownership, relationship) &&
					!hasStructuralLink(model, child, Kind::Descriptive, relationship))
				planModuleMove(model, child, nullptr, moves);
		}
		Renames names;
		LinkIntents intents;
		QHash<Constraint *, Table *> retargeted;
		planNames(model, moves, fk, names, intents, retargeted);
		const auto removed = removal.removedObjects(fk);
		validateNames(model, moves, names, intents, removed, {});

		operations->startOperationChain(true);
		changing_model = true;
		removeForeignKey(operations, owner, fk, removal);
		applyPlannedNames(model, operations, names, intents, retargeted, removed, {owner});
		operations->finishOperationChain();
		return true;
	}
	catch(...)
	{
		if(changing_model)
			rollBackRemoval(operations, initial_operation);
		throw;
	}
}

bool Mdm::disconnectModuleRelationship(QWidget *parent, DatabaseModel *model, OperationList *operations,
									   BaseRelationship *relationship, bool keep_path)
{
	try
	{
		return removeModuleRelationship(model, operations, relationship, keep_path);
	}
	catch(const std::runtime_error &failure)
	{
		QMessageBox::warning(parent, tr("Disconnect relationship"), QString::fromUtf8(failure.what()));
	}
	catch(Exception &failure)
	{
		QMessageBox::warning(parent, tr("Disconnect relationship"), failure.getErrorMessage());
	}
	return false;
}
