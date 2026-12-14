/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#include "mdmchangeregister.h"
#include "databasemodel.h"
#include "mdm.h"
#include <QCoreApplication>
#include <QFileInfo>
#include <QMap>
#include <QRegularExpression>
#include <QSet>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <algorithm>

namespace
{
const auto marker = QStringLiteral("\n<!-- pgmodeler-mdm-change-register\n");
const auto instruction_kind = QStringLiteral("instruction");

struct MemberState
{
	QString name;
	QString type;
	QString base_type;
	QString definition;
	bool required = false;
};

struct Member
{
	QString id;
	bool constraint = false;
	unsigned object_id = 0;
	MemberState original, current;
	bool present = true;
};

struct TableState
{
	QString id;
	unsigned object_id = 0;
	QString original_name, name;
	bool is_new = false;
	bool deleted = false;
	QList<Member> members;
	QString original_definition, deleted_definition;
	QStringList deleted_dependencies;
};

QString tr(const char *text)
{
	return QCoreApplication::translate("MdmChangeRegister", text);
}

bool isMigrationConstraint(TableObject *object)
{
	if(auto *constraint = dynamic_cast<Constraint *>(object))
	{
		auto type = constraint->getConstraintType();
		return type == ConstraintType::Unique || type == ConstraintType::Check || type == ConstraintType::Exclude;
	}
	return false;
}

MemberState snapshot(TableObject *object)
{
	MemberState state;
	state.name = object->getName();
	if(auto *column = dynamic_cast<Column *>(object))
	{
		auto type = column->getType();
		state.type = *type;
		state.base_type = ~type;
		state.required = column->isNotNull();
	}
	else
	{
		auto *constraint = static_cast<Constraint *>(object);
		state.type = ~constraint->getConstraintType();
		state.definition = constraint->getSourceCode(SchemaParser::XmlCode);
		const auto end = state.definition.indexOf('>');
		if(end >= 0)
		{
			static const QRegularExpression identity(QStringLiteral(R"( (?:name|table)="[^"]*")"));
			QString header = state.definition.left(end);
			header.remove(identity);
			state.definition.replace(0, end, header);
		}
	}
	return state;
}

QList<TableObject *> trackedMembers(Table *table)
{
	QList<TableObject *> objects;
	for(auto *column : *table->getObjectList(ObjectType::Column))
		if(!column->isAddedByRelationship())
			objects.append(column);
	for(auto *constraint : *table->getObjectList(ObjectType::Constraint))
		if(!constraint->isAddedByRelationship() && isMigrationConstraint(constraint))
			objects.append(constraint);
	return objects;
}

void writeState(QXmlStreamWriter &xml, const QString &tag, const MemberState &state)
{
	if(state.name.isEmpty())
		return;
	xml.writeStartElement(tag);
	xml.writeAttribute("name", state.name);
	xml.writeAttribute("type", state.type);
	if(!state.base_type.isEmpty())
	{
		xml.writeAttribute("base-type", state.base_type);
		xml.writeAttribute("not-null", state.required ? "true" : "false");
	}
	if(!state.definition.isEmpty())
		xml.writeCharacters(state.definition);
	xml.writeEndElement();
}

MemberState readState(QXmlStreamReader &xml)
{
	const auto attributes = xml.attributes();
	return {attributes.value("name").toString(), attributes.value("type").toString(),
			attributes.value("base-type").toString(), xml.readElementText(),
			attributes.value("not-null") == QLatin1String("true")};
}
}

struct Mdm::ChangeRegister::Data
{
	DatabaseModel *model;
	bool enabled = false;
	quint64 next_id = 1;
	QList<TableState> tables;
	QHash<QString, MigrationEntry> changes;
	QStringList order;

	QString newId() { return QString::number(next_id++); }

	TableState start(Table *table, bool is_new)
	{
		TableState entry;
		entry.id = newId();
		entry.object_id = table->getObjectId();
		entry.name = table->getSignature();
		entry.is_new = is_new;
		if(!is_new)
		{
			entry.original_name = entry.name;
			entry.original_definition = table->getSourceCode(SchemaParser::XmlCode);
		}
		for(auto *object : trackedMembers(table))
		{
			auto state = snapshot(object);
			entry.members.append(Member{newId(), isMigrationConstraint(object), object->getObjectId(),
								is_new ? MemberState{} : state, state, true});
		}
		return entry;
	}

	bool update(TableState &table, Table *live, bool restore_column_order)
	{
		table.object_id = live->getObjectId();
		table.name = live->getSignature();
		table.deleted = false;
		const auto objects = trackedMembers(live);
		QSet<unsigned> live_ids;
		for(auto *object : objects)
			live_ids.insert(object->getObjectId());

		for(auto &member : table.members)
			member.present = false;
		for(auto *object : objects)
		{
			const bool constraint = isMigrationConstraint(object);
			const auto object_id = object->getObjectId();
			const QString name = object->getName();
			auto found = std::find_if(table.members.begin(), table.members.end(), [&](const Member &member) {
				return member.constraint == constraint && member.object_id == object_id;
			});
			if(found == table.members.end())
				found = std::find_if(table.members.begin(), table.members.end(), [&](const Member &member) {
					return member.constraint == constraint && !member.present && !live_ids.contains(member.object_id) &&
						   (member.current.name == name || member.original.name == name);
				});
			auto state = snapshot(object);
			if(found == table.members.end())
				table.members.append(Member{newId(), constraint, object_id, {}, state, true});
			else
			{
				found->object_id = object_id;
				found->current = state;
				found->present = true;
			}
		}

		table.members.removeIf([](const Member &member) { return !member.present && member.original.name.isEmpty(); });
		if(!restore_column_order)
			return false;

		// Native relationship columns are managed by pgModeler. Sort the tracked columns in their existing slots.
		QList<unsigned> column_positions;
		for(unsigned i = 0; i < live->getColumnCount(); ++i)
			if(!live->getColumn(i)->isAddedByRelationship())
				column_positions.append(i);
		bool reordered = false;
		qsizetype slot = 0;
		for(const auto &member : table.members)
		{
			if(member.constraint || !member.present)
				continue;
			const auto current = live->getObjectIndex(member.current.name, ObjectType::Column);
			const auto expected = column_positions.at(slot++);
			if(current >= 0 && static_cast<unsigned>(current) != expected)
			{
				live->swapObjectsIndexes(ObjectType::Column, expected, static_cast<unsigned>(current));
				reordered = true;
			}
		}
		if(reordered)
		{
			live->resetHashCode();
			live->setModified(true);
		}
		return reordered;
	}

	void record(const TableState &table, const QString &entity_id, const QString &kind, const QString &object,
				const QString &before, const QString &after, bool exists, bool active)
	{
		const auto id = entity_id + ':' + kind;
		if(!exists && changes.value(id).instruction.isEmpty())
		{
			changes.remove(id);
			order.removeAll(id);
			return;
		}
		if(!changes.contains(id))
			order.append(id);
		auto instruction = changes.value(id).instruction;
		changes.insert(id, {id, kind, table.original_name.isEmpty() ? table.name : table.original_name,
							object, before, after, instruction, active && exists});
	}

	void updateEntries()
	{
		// Preserve instruction text and order while recomputing activity from the persisted snapshots.
		for(auto &entry : changes)
			if(entry.kind != instruction_kind)
				entry.active = false;
		QSet<QString> entities;
		for(const auto &table : tables)
		{
			entities.insert(table.id);
			record(table, table.id, "add-table", {}, {}, table.name, table.is_new, true);
			record(table, table.id, "delete-table", {}, table.name, {}, table.deleted, true);
			record(table, table.id, "rename-table", {}, table.original_name, table.name,
				   !table.is_new && table.original_name != table.name, !table.deleted);
			for(const auto &member : table.members)
			{
				entities.insert(member.id);
				if(table.is_new)
					continue;
				const auto &original = member.original, &current = member.current;
				const bool added = original.name.isEmpty();
				const auto object_name = added ? current.name : original.name;
				const auto add_kind = member.constraint ? QStringLiteral("add-constraint") : QStringLiteral("add-column");
				const auto delete_kind = member.constraint ? QStringLiteral("delete-constraint") : QStringLiteral("delete-column");
				const bool live = !table.deleted && member.present;
				record(table, member.id, add_kind, object_name, {}, current.type, added, live);
				record(table, member.id, delete_kind, object_name, current.type, {},
					   !added && !member.present, !table.deleted);
				if(added)
					continue;
				if(member.constraint)
				{
					record(table, member.id, "change-constraint", object_name, original.name, current.name,
						   original.name != current.name || original.type != current.type ||
						   original.definition != current.definition, live);
					continue;
				}
				record(table, member.id, "rename-column", object_name, original.name, current.name,
					   original.name != current.name, live);
				const bool base_changed = original.base_type != current.base_type;
				record(table, member.id, "change-type", object_name, original.type, current.type, base_changed, live);
				record(table, member.id, "change-type-parameters", object_name, original.type, current.type,
					   !base_changed && original.type != current.type, live);
				record(table, member.id, "change-not-null", object_name,
					   original.required ? "NOT NULL" : "NULL", current.required ? "NOT NULL" : "NULL",
					   original.required != current.required, live);
			}
		}
		// Rebookmarked operations are in changes. An inactive nested operation can still be current
		// while a parent table is deleted, so track membership separately from the visible active flag.
		for(auto it = changes.begin(); it != changes.end();)
		{
			const auto &entry = it.value();
			const auto key = it.key();
			if(entry.kind != instruction_kind && !entities.contains(key.section(':', 0, 0)))
			{
				it = changes.erase(it);
				continue;
			}
			++it;
		}
		order.removeIf([&](const QString &id) { return !changes.contains(id); });
	}

	void writeOperations(QXmlStreamWriter &xml, const QString &entity) const
	{
		for(qsizetype position = 0; position < order.size(); ++position)
		{
			const auto &id = order.at(position);
			if(id.section(':', 0, 0) != entity)
				continue;
			const auto &entry = changes[id];
			xml.writeStartElement(entry.kind == instruction_kind ? "instruction" : "operation");
			xml.writeAttribute("id", id);
			xml.writeAttribute("kind", entry.kind);
			xml.writeAttribute("sequence", QString::number(position + 1));
			xml.writeAttribute("active", entry.active ? "true" : "false");
			if(!entry.before.isEmpty())
				xml.writeAttribute("before", entry.before);
			if(!entry.after.isEmpty())
				xml.writeAttribute("after", entry.after);
			xml.writeCharacters(entry.instruction);
			xml.writeEndElement();
		}
	}

	void readOperation(QXmlStreamReader &xml, const QString &table, const QString &object, QMap<int, QString> &sequence)
	{
		const auto attributes = xml.attributes();
		const auto id = attributes.value("id").toString();
		const auto kind = attributes.value("kind").toString();
		const auto position = attributes.value("sequence").toInt();
		const bool active = attributes.value("active") != QLatin1String("false");
		const auto before = attributes.value("before").toString(), after = attributes.value("after").toString();
		auto note = xml.readElementText();
		if(id.isEmpty() || position <= 0 || sequence.contains(position) || changes.contains(id))
		{
			xml.raiseError(tr("Invalid or duplicate migration operation."));
			return;
		}
		sequence.insert(position, id);
		changes.insert(id, {id, kind, table, object, before, after, note, active});
	}
};

Mdm::ChangeRegister::ChangeRegister(DatabaseModel *model) : data(std::make_unique<Data>())
{
	data->model = model;
}

Mdm::ChangeRegister::~ChangeRegister() = default;

bool Mdm::ChangeRegister::isEnabled() const
{
	return data->enabled;
}

void Mdm::ChangeRegister::enable(const QString &filename)
{
	if(data->enabled || QFileInfo(filename).fileName().compare(QStringLiteral("changes.dbm"), Qt::CaseInsensitive) != 0)
		return;
	data->enabled = true;
	for(auto *object : *data->model->getObjectList(ObjectType::Table))
		if(!Mdm::isExternal(object))
			data->tables.append(data->start(static_cast<Table *>(object), false));
}

void Mdm::ChangeRegister::load(const QString &filename, const QString &source)
{
	const auto start = source.indexOf(marker);
	if(start < 0)
	{
		enable(filename);
		return;
	}
	const auto offset = start + marker.size();
	const auto end = source.indexOf(QStringLiteral("-->"), offset);
	QXmlStreamReader xml(source.mid(offset, end - offset));
	data->enabled = true;
	QMap<int, QString> sequence;
	if(!xml.readNextStartElement() || xml.name() != QLatin1String("change-register") ||
	   xml.attributes().value("version") != QLatin1String("1"))
		xml.raiseError(tr("Unsupported migration register format."));
	else
	{
		data->next_id = std::max<quint64>(xml.attributes().value("next-id").toULongLong(), 1);
		while(xml.readNextStartElement())
		{
			if(xml.name() == QLatin1String("instruction"))
			{
				data->readOperation(xml, {}, {}, sequence);
				continue;
			}
			if(xml.name() != QLatin1String("table"))
			{
				xml.skipCurrentElement();
				continue;
			}
			const auto attributes = xml.attributes();
			TableState entry;
			entry.id = attributes.value("id").toString();
			entry.is_new = attributes.value("is-new") == QLatin1String("true");
			entry.deleted = attributes.value("deleted") == QLatin1String("true");
			entry.name = attributes.value("current-name").toString();
			const auto key = attributes.value("name").toString();
			if(!entry.is_new)
				entry.original_name = key;
			auto *live = entry.deleted ? nullptr : data->model->getTable(entry.name);
			if(live)
				entry.object_id = live->getObjectId();

			while(xml.readNextStartElement())
			{
				const auto tag = xml.name();
				if(tag == QLatin1String("operation"))
					data->readOperation(xml, key, {}, sequence);
				else if(tag == QLatin1String("original-table"))
					entry.original_definition = xml.readElementText();
				else if(tag == QLatin1String("deleted-table"))
					entry.deleted_definition = xml.readElementText();
				else if(tag == QLatin1String("dependency"))
					entry.deleted_dependencies.append(xml.readElementText());
				else if(tag == QLatin1String("column") || tag == QLatin1String("constraint"))
				{
					Member member;
					member.constraint = tag == QLatin1String("constraint");
					member.id = xml.attributes().value("id").toString();
					member.present = xml.attributes().value("deleted") != QLatin1String("true");
					const auto object = xml.attributes().value("name").toString();
					while(xml.readNextStartElement())
					{
						if(xml.name() == QLatin1String("original"))
							member.original = readState(xml);
						else if(xml.name() == QLatin1String("current"))
							member.current = readState(xml);
						else if(xml.name() == QLatin1String("operation"))
							data->readOperation(xml, key, object, sequence);
						else
							xml.skipCurrentElement();
					}
					if(live && member.present)
						if(auto *object = live->getObject(member.current.name, member.constraint ?
														 ObjectType::Constraint : ObjectType::Column))
							member.object_id = object->getObjectId();
					entry.members.append(member);
				}
				else
					xml.skipCurrentElement();
			}
			data->tables.append(entry);
		}
	}

	if(xml.hasError())
		throw Exception(xml.errorString(), ErrorCode::InvalidSyntax, PGM_FUNC, PGM_FILE, PGM_LINE);
	data->order = sequence.values();
	for(auto *object : *data->model->getObjectList(ObjectType::Table))
		if(!Mdm::isExternal(object) && std::none_of(data->tables.cbegin(), data->tables.cend(), [&](const TableState &table) {
			return table.object_id == object->getObjectId();
		}))
			data->tables.append(data->start(static_cast<Table *>(object), false));
}

QByteArray Mdm::ChangeRegister::save()
{
	if(!data->enabled)
		return {};
	refresh();
	if(data->order.isEmpty())
		return {};

	QByteArray payload;
	QXmlStreamWriter xml(&payload);
	xml.setAutoFormatting(true);
	xml.writeStartElement("change-register");
	xml.writeAttribute("version", "1");
	xml.writeAttribute("next-id", QString::number(data->next_id));
	QSet<QString> operation_entities;
	for(const auto &id : data->order)
		operation_entities.insert(id.section(':', 0, 0));

	for(const auto &table : data->tables)
	{
		if(!operation_entities.contains(table.id) &&
		   std::none_of(table.members.cbegin(), table.members.cend(), [&](const Member &member) {
			   return operation_entities.contains(member.id);
		   }))
			continue;
		xml.writeStartElement("table");
		xml.writeAttribute("id", table.id);
		xml.writeAttribute("name", table.is_new ? table.name : table.original_name);
		xml.writeAttribute("is-new", table.is_new ? "true" : "false");
		xml.writeAttribute("deleted", table.deleted ? "true" : "false");
		xml.writeAttribute("current-name", table.name);
		if(!table.original_definition.isEmpty())
			xml.writeTextElement("original-table", table.original_definition);
		if(table.deleted)
		{
			xml.writeTextElement("deleted-table", table.deleted_definition);
			for(const auto &definition : table.deleted_dependencies)
				xml.writeTextElement("dependency", definition);
		}
		data->writeOperations(xml, table.id);
		for(const auto &member : table.members)
		{
			xml.writeStartElement(member.constraint ? "constraint" : "column");
			xml.writeAttribute("id", member.id);
			xml.writeAttribute("name", member.original.name.isEmpty() ? member.current.name : member.original.name);
			xml.writeAttribute("deleted", member.present ? "false" : "true");
			writeState(xml, "original", member.original);
			writeState(xml, "current", member.current);
			data->writeOperations(xml, member.id);
			xml.writeEndElement();
		}
		xml.writeEndElement();
	}
	for(const auto &id : data->order)
		if(data->changes.value(id).kind == instruction_kind)
			data->writeOperations(xml, id.section(':', 0, 0));
	xml.writeEndElement();
	// XML comments keep older readers and their native DBM DTD compatible.
	return marker.toUtf8() + payload.replace("--", "-&#45;") + "\n-->\n";
}

bool Mdm::ChangeRegister::refresh(bool restore_column_order)
{
	if(!data->enabled)
		return false;
	QHash<unsigned, Table *> live;
	for(auto *object : *data->model->getObjectList(ObjectType::Table))
		if(!Mdm::isExternal(object))
			live.insert(object->getObjectId(), static_cast<Table *>(object));
	bool reordered = false;
	for(auto &table : data->tables)
	{
		if(auto *existing = live.take(table.object_id))
			reordered |= data->update(table, existing, restore_column_order);
		else
			table.deleted = true;
	}
	data->tables.removeIf([](const TableState &table) { return table.is_new && table.deleted; });
	for(auto *object : *data->model->getObjectList(ObjectType::Table))
		if(live.contains(object->getObjectId()))
			data->tables.append(data->start(static_cast<Table *>(object), true));
	data->updateEntries();
	return reordered;
}

void Mdm::ChangeRegister::rememberRemoval(Table *table)
{
	if(!data->enabled)
		return;
	for(auto &entry : data->tables)
		if(entry.object_id == table->getObjectId() && !entry.is_new)
		{
			data->update(entry, table, false);
			entry.deleted_definition = table->getSourceCode(SchemaParser::XmlCode);
			entry.deleted_dependencies.clear();
			std::vector<Constraint *> keys;
			table->getForeignKeys(keys);
			for(auto *key : keys)
				entry.deleted_dependencies.append(key->getSourceCode(SchemaParser::XmlCode));
			for(auto *index : *table->getObjectList(ObjectType::Index))
				if(!index->isAddedByRelationship())
					entry.deleted_dependencies.append(index->getSourceCode(SchemaParser::XmlCode));
			return;
		}
}

QList<Mdm::MigrationEntry> Mdm::ChangeRegister::entries(bool show_inactive) const
{
	QList<MigrationEntry> result;
	for(const auto &id : data->order)
	{
		const auto &entry = data->changes[id];
		if(entry.active || show_inactive)
			result.append(entry);
	}
	return result;
}

QString Mdm::ChangeRegister::addInstruction(const QString &instruction)
{
	const auto id = data->newId() + ':' + instruction_kind;
	data->changes.insert(id, {id, instruction_kind, {}, {}, {}, {}, instruction, true});
	data->order.append(id);
	return id;
}

void Mdm::ChangeRegister::setInstruction(const QString &id, const QString &instruction)
{
	if(auto entry = data->changes.find(id); entry != data->changes.end())
		entry->instruction = instruction;
}

void Mdm::ChangeRegister::removeInstruction(const QString &id)
{
	if(data->changes.value(id).kind == instruction_kind)
	{
		data->changes.remove(id);
		data->order.removeAll(id);
	}
}

void Mdm::ChangeRegister::move(const QString &id, const QString &relative_to)
{
	const auto current = data->order.indexOf(id);
	const auto target = data->order.indexOf(relative_to);
	if(current >= 0 && target >= 0 && current != target)
		data->order.move(current, target);
}

Table *Mdm::ChangeRegister::restoreTable(const QString &id)
{
	if(data->changes.value(id).kind != QStringLiteral("delete-table"))
		return nullptr;
	for(auto &entry : data->tables)
		if(entry.id == id.section(':', 0, 0) && entry.deleted && !entry.is_new)
		{
			if(data->model->getObject(entry.name, {ObjectType::Table, ObjectType::ForeignTable, ObjectType::View}))
				throw Exception(tr("A relation named %1 already exists.").arg(entry.name),
								ErrorCode::AsgDuplicatedObject, PGM_FUNC, PGM_FILE, PGM_LINE);

			auto *parser = data->model->getXMLParser();
			parser->restartParser();
			parser->loadXMLBuffer(entry.deleted_definition);
			auto restored = std::unique_ptr<Table>(data->model->createTable());
			auto *table = restored.get();
			data->model->addTable(table);
			restored.release();
			try
			{
				for(const auto &definition : entry.deleted_dependencies)
				{
					parser->restartParser();
					parser->loadXMLBuffer(definition);
					if(parser->getElementName() == QLatin1String("constraint"))
					{
						auto key = std::unique_ptr<Constraint>(data->model->createConstraint(table));
						table->addConstraint(key.get());
						key.release();
					}
					else
					{
						auto index = std::unique_ptr<Index>(data->model->createIndex());
						table->addIndex(index.get());
						index.release();
					}
				}
				data->model->updateTableFKRelationships(table);
			}
			catch(...)
			{
				data->model->removeTable(table);
				throw;
			}
			entry.object_id = table->getObjectId();
			entry.deleted = false;
			refresh(true);
			return table;
		}
	return nullptr;
}

void Mdm::ChangeRegister::clear()
{
	data->tables.clear();
	data->order.clear();
	data->changes.clear();
	for(auto *object : *data->model->getObjectList(ObjectType::Table))
		if(!Mdm::isExternal(object))
			data->tables.append(data->start(static_cast<Table *>(object), false));
}
