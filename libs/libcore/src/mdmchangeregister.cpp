/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#include "mdmchangeregister.h"
#include "databasemodel.h"
#include "mdm.h"
#include "mdmconstraints.h"
#include "operationlist.h"
#include <QCoreApplication>
#include <QFileInfo>
#include <QMap>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QSet>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <algorithm>
#include <utility>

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
	bool required = false, generated = false;
	QString identity, column_xml;
};

struct Member
{
	QString id;
	ObjectType type = ObjectType::Column;
	unsigned object_id = 0;
	MemberState original, current;
	bool present = true;
	bool draft = false;
};

struct TableState
{
	QString id;
	unsigned object_id = 0;
	QString original_name, name;
	bool is_new = false;
	bool deleted = false;
	bool draft = false;
	QList<Member> members;
	QString original_definition, deleted_definition;
	QStringList deleted_dependencies;
};

QString tr(const char *text)
{
	return QCoreApplication::translate("MdmChangeRegister", text);
}

QDateTime registerMinute(const QDateTime &value)
{
	if(!value.isValid())
		return {};
	auto utc = value.toUTC();
	utc.setTime(QTime(utc.time().hour(), utc.time().minute()));
	return utc;
}

const auto timestamp_format = QStringLiteral("yyyy-MM-dd'T'HH:mm'Z'");

bool namespaceDescendant(Table *table, Table *ancestor)
{
	if(table == ancestor || table->getSchema() != ancestor->getSchema())
		return false;
	const auto parent = Mdm::describe(ancestor);
	if(!parent)
		return false;
	const auto id = parent->fullMnemonic();
	if(Mdm::canTranslate(ancestor) && table->getName() == Mdm::translationTableName(ancestor->getName()))
		return true;
	if(const auto module = Mdm::describe(table))
		return module->path.startsWith(id);
	const auto separator = table->getName().indexOf('_');
	return separator >= id.size() && separator % 3 == 0 && table->getName().startsWith(id);
}

QString memberTag(ObjectType type)
{
	if(type == ObjectType::Constraint) return "constraint";
	if(type == ObjectType::Index) return "index";
	if(type == ObjectType::Trigger) return "trigger";
	if(type == ObjectType::Sequence) return "sequence";
	if(type == ObjectType::View) return "materialized-view";
	if(type == ObjectType::Domain) return "domain";
	return "column";
}

ObjectType memberType(const QString &tag)
{
	if(tag == "constraint") return ObjectType::Constraint;
	if(tag == "index") return ObjectType::Index;
	if(tag == "trigger") return ObjectType::Trigger;
	if(tag == "sequence") return ObjectType::Sequence;
	if(tag == "materialized-view") return ObjectType::View;
	if(tag == "domain") return ObjectType::Domain;
	return ObjectType::Column;
}

bool isManagedConstraintName(Table *table, const QString &name)
{
	if(name.endsWith("_au") || name.endsWith("_ac") || name.endsWith("_ae"))
		return true;
	if(Mdm::isLanguageExtension(table))
	{
		if(name.endsWith("_c") || name.endsWith("_sc"))
			return true;
		auto *primary = table->getPrimaryKey();
		if(!primary || primary->getColumnCount(Constraint::SourceCols) != 1)
			return false;
		const auto id = primary->getColumn(0, Constraint::SourceCols)->getName().chopped(3);
		return name == id + "_l_language_u" || name == id + "_l_stdLanguageCode_c";
	}
	const auto module = Mdm::describe(table);
	if(!module)
		return false;
	const auto id = module->fullMnemonic();
	if(Mdm::isNamespace(table))
		return name == id + "_empty_c";
	if(table->getName().endsWith("_d") && (name == id + "_name_u" || name == id + "_ordinal_u"))
		return true;
	if(table->getName().endsWith("_e"))
		return name == id + "_code_u" || name == id + "_label_u";
	if(name == id + "_effectivnes_e" || name == id + "_effectivity_c")
		return true;
	return std::any_of(Mdm::effectivityColumns().cbegin(), Mdm::effectivityColumns().cend(),
					   [&](const QString &field) { return name == id + '_' + field + "_u"; });
}

bool isMigrationConstraint(TableObject *object)
{
	if(auto *constraint = dynamic_cast<Constraint *>(object))
	{
		auto type = constraint->getConstraintType();
		const auto name = constraint->getName();
		return (type == ConstraintType::Unique || type == ConstraintType::Check || type == ConstraintType::Exclude) &&
			   !isManagedConstraintName(dynamic_cast<Table *>(constraint->getParentTable()), name);
	}
	return false;
}

MemberState snapshot(BaseObject *object)
{
	MemberState state;
	state.name = object->getName();
	if(auto *column = dynamic_cast<Column *>(object))
	{
		auto type = column->getType();
		state.type = *type;
		state.base_type = ~type;
		state.required = column->isNotNull();
		state.definition = column->getSequence() || column->isIdentity() ? QString() : column->getDefaultValue();
		state.generated = column->isGenerated();
		if(column->isIdentity())
			state.identity = ~column->getIdentityType();
		state.column_xml = column->getSourceCode(SchemaParser::XmlCode);
	}
	else
	{
		if(auto *constraint = dynamic_cast<Constraint *>(object))
			state.type = ~constraint->getConstraintType();
		else
			state.type = memberTag(object->getObjectType());
		state.definition = object->getSourceCode(SchemaParser::XmlCode);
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

bool canDraftColumn(Table *table, Column *column)
{
	return column && !column->isAddedByRelationship() && !Mdm::isAuditColumn(column->getName()) &&
			!table->isConstraintRefColumn(column, ConstraintType::PrimaryKey) &&
			(!Mdm::isLanguageExtension(table) ||
			 (column->getName() != "languageCode" && !column->getName().endsWith("__")));
}

QList<TableObject *> trackedMembers(Table *table)
{
	QList<TableObject *> objects;
	for(auto *column : *table->getObjectList(ObjectType::Column))
		if(!column->isAddedByRelationship() && !Mdm::isAuditColumn(column->getName()))
			objects.append(column);
	for(auto *constraint : *table->getObjectList(ObjectType::Constraint))
		if(!constraint->isAddedByRelationship() && isMigrationConstraint(constraint))
			objects.append(constraint);
	for(auto type : {ObjectType::Index, ObjectType::Trigger})
		for(auto *object : *table->getObjectList(type))
			if(!object->isAddedByRelationship() && (type == ObjectType::Index ? object->getName().endsWith("_i") :
													!object->getName().endsWith("_audit_t")))
				objects.append(object);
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
		if(state.generated)
			xml.writeAttribute("generated", "true");
		if(!state.identity.isEmpty())
			xml.writeAttribute("identity", state.identity);
	if(!state.column_xml.isEmpty())
		xml.writeAttribute("column-xml", state.column_xml);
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
			attributes.value("not-null") == QLatin1String("true"), attributes.value("generated") == QLatin1String("true"),
			attributes.value("identity").toString(), attributes.value("column-xml").toString()};
}

struct DomainDefinition
{
	QXmlStreamAttributes type;
	QString default_value, collation;
	bool required = false;
	attribs_map checks;
};

DomainDefinition domainDefinition(const QString &definition)
{
	DomainDefinition result;
	QXmlStreamReader xml(definition);
	if(!xml.readNextStartElement())
		return result;
	result.required = xml.attributes().value("not-null") == QLatin1String("true");
	result.default_value = xml.attributes().value("default-value").toString();
	while(xml.readNextStartElement())
	{
		if(xml.name() == QLatin1String("type"))
			result.type = xml.attributes();
		else if(xml.name() == QLatin1String("collation"))
			result.collation = xml.attributes().value("name").toString();
		else if(xml.name() == QLatin1String("constraint"))
		{
			const auto name = xml.attributes().value("name").toString();
			if(xml.readNextStartElement() && xml.name() == QLatin1String("expression"))
			{
				result.checks[name] = xml.readElementText().trimmed();
				xml.readNext();
				while(!xml.atEnd() && !(xml.isEndElement() && xml.name() == QLatin1String("constraint")))
					xml.readNext();
				continue;
			}
		}
		xml.skipCurrentElement();
	}
	return result;
}

void repairLegacyIdentity(TableState &table)
{
	QHash<QString, QString> identities;
	QXmlStreamReader xml(table.original_definition);
	if(!xml.readNextStartElement())
		return;
	while(xml.readNextStartElement())
	{
		if(xml.name() == QLatin1String("column"))
		{
			const auto attributes = xml.attributes();
			if(attributes.hasAttribute("identity-type"))
				identities.insert(attributes.value("name").toString(), attributes.value("identity-type").toString());
		}
		xml.skipCurrentElement();
	}
	for(auto &member : table.members)
		if(member.type == ObjectType::Column && member.original.identity.isEmpty())
			member.original.identity = identities.value(member.original.name);
}

QString rebindColumnNames(QString definition, Table *table, const QList<Member> &members)
{
	QHash<QString, QString> renamed;
	for(const auto &member : members)
		if(member.type == ObjectType::Column && member.present && !member.original.name.isEmpty() &&
		   member.original.name != member.current.name && !table->getColumn(member.original.name) && table->getColumn(member.current.name))
		{
			const auto original = member.original.name.toHtmlEscaped(), current = member.current.name.toHtmlEscaped();
			renamed.insert(original, current);
			definition.replace("<column name=\"" + original + '"', "<column name=\"" + current + '"');
		}
	if(renamed.isEmpty())
		return definition;
	static const QRegularExpression column_list(QStringLiteral(R"xml(<columns names="([^"]*)"([^>]*)>)xml"));
	// Process back to front so replacements leave the other capture offsets valid.
	QList<QRegularExpressionMatch> matches;
	for(const auto &match : column_list.globalMatch(definition))
		matches.prepend(match);
	for(const auto &match : matches)
	{
		if(match.captured(2).contains(QStringLiteral("ref-type=\"dst-columns\"")))
			continue;
		auto names = match.captured(1).split(',');
		for(auto &name : names)
			name = renamed.value(name, name);
		definition.replace(match.capturedStart(1), match.capturedLength(1), names.join(','));
	}
	return definition;
}
}

struct Mdm::ChangeRegister::Data
{
	DatabaseModel *model;
	QHash<unsigned, MigrationTableStatus> table_status;
	QHash<unsigned, QHash<unsigned, bool>> column_drafts;
	bool enabled = false;
	quint64 next_id = 1;
	QList<TableState> tables;
	QList<Member> standalone;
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
			entry.members.append(Member{newId(), object->getObjectType(), object->getObjectId(),
								is_new ? MemberState{} : state, state, true});
		}
		return entry;
	}

	bool update(TableState &table, Table *live, bool restore_column_order)
	{
		table.object_id = live->getObjectId();
		table.name = live->getSignature();
		table.deleted = false;
		table.members.removeIf([&](const Member &member) {
			return member.type == ObjectType::Constraint &&
				isManagedConstraintName(live, member.original.name.isEmpty() ? member.current.name : member.original.name);
		});
		const auto objects = trackedMembers(live);
		QSet<unsigned> live_ids;
		for(auto *object : objects)
			live_ids.insert(object->getObjectId());

		for(auto &member : table.members)
			member.present = false;
		for(auto *object : objects)
		{
			const auto type = object->getObjectType();
			const auto object_id = object->getObjectId();
			const QString name = object->getName();
			auto found = std::find_if(table.members.begin(), table.members.end(), [&](const Member &member) {
				return member.type == type && member.object_id == object_id;
			});
			if(found == table.members.end())
				found = std::find_if(table.members.begin(), table.members.end(), [&](const Member &member) {
					return member.type == type && !member.present && !live_ids.contains(member.object_id) &&
						   (member.current.name == name || member.original.name == name);
				});
			auto state = snapshot(object);
			if(found == table.members.end())
				table.members.append(Member{newId(), type, object_id, {}, state, true});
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

		QStringList columns;
		for(const auto &member : table.members)
			if(member.type == ObjectType::Column && member.present)
				columns.append(member.current.name);
		return Mdm::applyColumnOrder(live, columns, true);
	}

	void record(const TableState &table, const QString &entity_id, const QString &kind, const QString &object,
				const QString &before, const QString &after, bool exists, bool active)
	{
		const auto id = entity_id + ':' + kind;
		const auto previous = changes.constFind(id);
		const bool inserted = previous == changes.cend();
		if(!exists && (inserted || previous->instruction.isEmpty()))
		{
			changes.remove(id);
			order.removeAll(id);
			return;
		}
		if(inserted)
			order.append(id);
		const auto instruction = inserted ? QString() : previous->instruction;
		const auto created_at = inserted ? registerMinute(QDateTime::currentDateTimeUtc()) : previous->created_at;
		const auto instruction_changed_at = inserted ? QDateTime() : previous->instruction_changed_at;
		changes.insert(id, {id, kind, table.original_name.isEmpty() ? table.name : table.original_name,
							object, before, after, instruction, active && exists, created_at, instruction_changed_at});
	}

	void scanStandalone(bool baseline)
	{
		static const QRegularExpression sequence_name("^([a-z][a-z0-9]{2})+_[a-z][A-Za-z0-9]*_s$");
		standalone.removeIf([](const Member &member) {
			if(member.type != ObjectType::Domain)
				return false;
			const auto managed = [](QString signature) {
				if(!signature.startsWith("public."))
					return false;
				return Mdm::isStandardDomain("public", signature.mid(7).remove('"'));
			};
			return managed(member.original.name) || managed(member.current.name);
		});
		for(auto &member : standalone)
			member.present = false;
		for(auto type : {ObjectType::Sequence, ObjectType::View, ObjectType::Domain})
			for(auto *object : *model->getObjectList(type))
			{
				if(object->isSQLDisabled() || Mdm::isExternal(object))
					continue;
				if(type == ObjectType::Domain && Mdm::isStandardDomain(object->getSchema()->getName(), object->getName()))
					continue;
				if(type == ObjectType::View && !static_cast<View *>(object)->isMaterialized())
					continue;
				if(type == ObjectType::Sequence && (!sequence_name.match(object->getName()).hasMatch() ||
				   object->getName().endsWith("_l_s")))
					continue;
				auto state = snapshot(object);
				state.name = object->getSignature();
				const auto id = object->getObjectId();
				auto candidate = std::find_if(standalone.begin(), standalone.end(), [&](const Member &member) {
					return member.type == type && (member.object_id == id ||
						   (!member.present && !member.object_id && member.current.name == state.name));
				});
				if(candidate == standalone.end())
					standalone.append(Member{newId(), type, id, baseline ? state : MemberState{}, state, true});
				else
				{
					candidate->object_id = id;
					candidate->current = state;
					candidate->present = true;
				}
			}
		standalone.removeIf([](const Member &member) { return !member.present && member.original.name.isEmpty(); });
	}

	void updateEntries()
	{
		QHash<unsigned, Table *> live_tables;
		for(auto *object : *model->getObjectList(ObjectType::Table))
			live_tables.insert(object->getObjectId(), static_cast<Table *>(object));
		QList<Table *> explicit_drafts;
		for(const auto &table : tables)
			if(table.is_new && table.draft && !table.deleted)
				if(auto *live = live_tables.value(table.object_id))
					explicit_drafts.append(live);

		QHash<unsigned, MigrationTableStatus> statuses;
		QHash<unsigned, QHash<unsigned, bool>> drafts;
		QHash<QString, QString> renamed_domains;
		for(const auto &member : standalone)
			if(member.type == ObjectType::Domain && member.present && !member.original.name.isEmpty() &&
			   member.original.name != member.current.name)
				renamed_domains.insert(member.original.name, member.current.name);
		// Preserve instruction text and order while recomputing activity from the persisted snapshots.
		for(auto &entry : changes)
			if(entry.kind != instruction_kind)
				entry.active = false;
		QSet<QString> entities;
		for(const auto &table : tables)
		{
			auto *live_table = live_tables.value(table.object_id);
			entities.insert(table.id);
			record(table, table.id, "add-table", {}, {}, table.name, table.is_new, true);
			if(table.is_new && !table.deleted)
				if(auto *live = live_tables.value(table.object_id))
				{
					const auto status = table.draft ? MigrationTableStatus::Draft :
						std::any_of(explicit_drafts.cbegin(), explicit_drafts.cend(), [live](auto *ancestor) {
							return namespaceDescendant(live, ancestor);
						}) ? MigrationTableStatus::InheritedDraft : MigrationTableStatus::New;
					statuses.insert(table.object_id, status);
					changes[table.id + ":add-table"].table_status = status;
				}
			record(table, table.id, "delete-table", {}, table.name, {}, table.deleted, true);
			record(table, table.id, "rename-table", {}, table.original_name, table.name,
				   !table.is_new && table.original_name != table.name, !table.deleted);
			for(const auto &member : table.members)
			{
				entities.insert(member.id);
				const auto &original = member.original, &current = member.current;
				const bool added = original.name.isEmpty();
				const auto object_name = added ? current.name : original.name;
				const auto add_kind = "add-" + memberTag(member.type);
				const auto delete_kind = "delete-" + memberTag(member.type);
				const bool live = !table.deleted && member.present;
				const bool new_column = added && live && live_table && member.type == ObjectType::Column &&
					canDraftColumn(live_table, live_table->getColumn(current.name));
				if(table.is_new && !new_column)
					continue;
				record(table, member.id, add_kind, object_name, {}, current.type, added, live);
				if(new_column)
				{
					drafts[table.object_id].insert(member.object_id, member.draft);
					auto &entry = changes[member.id + ":add-column"];
					entry.column_draft = member.draft;
					entry.current_table = table.name;
				}
				if(table.is_new)
					continue;
				record(table, member.id, delete_kind, object_name, current.type, {},
					   !added && !member.present, !table.deleted);
				if(added)
					continue;
				if(member.type != ObjectType::Column)
				{
					record(table, member.id, "change-" + memberTag(member.type), object_name, original.name, current.name,
						   original.name != current.name || original.type != current.type ||
						   original.definition != current.definition, live);
					continue;
				}
				record(table, member.id, "rename-column", object_name, original.name, current.name,
					   original.name != current.name, live);
				const auto expected_base = renamed_domains.value(original.base_type, original.base_type);
				const auto expected_type = original.base_type == expected_base ? original.type :
					QString(original.type).replace(0, original.base_type.size(), expected_base);
				const bool base_changed = expected_base != current.base_type;
				record(table, member.id, "change-type", object_name, original.type, current.type, base_changed, live);
				record(table, member.id, "change-type-parameters", object_name, original.type, current.type,
					   !base_changed && expected_type != current.type, live);
				record(table, member.id, "change-not-null", object_name,
					   original.required ? "NOT NULL" : "NULL", current.required ? "NOT NULL" : "NULL",
					   original.required != current.required, live);
				const auto original_default = original.generated ? QString() : original.definition;
				const auto current_default = current.generated ? QString() : current.definition;
				record(table, member.id, "change-default", object_name, original_default, current_default,
					   original_default != current_default, live);
				const auto original_expression = original.generated ? original.definition : QString();
				const auto current_expression = current.generated ? current.definition : QString();
				record(table, member.id, "change-generated-expression", object_name, original_expression, current_expression,
					   original.generated != current.generated || original_expression != current_expression, live);
				record(table, member.id, "change-identity", object_name, original.identity, current.identity,
					   original.identity != current.identity, live);
			}
		}
		for(const auto &member : standalone)
		{
			entities.insert(member.id);
			TableState context;
			const auto tag = memberTag(member.type);
			const auto &before = member.original, &after = member.current;
			const bool added = before.name.isEmpty();
			const auto name = added ? after.name : before.name;
			record(context, member.id, "add-" + tag, name, {}, after.name, added, member.present);
			record(context, member.id, "delete-" + tag, name, after.name, {}, !added && !member.present, true);
			record(context, member.id, "change-" + tag, name, before.name, after.name,
				   !added && (before.name != after.name || before.definition != after.definition), member.present);
		}
		// Rebookmarked operations are in changes. An inactive nested operation can still be current
		// while a parent table is deleted, so track membership separately from the visible active flag.
		for(auto it = changes.begin(); it != changes.end();)
		{
			const auto &entry = it.value();
			const auto key = it.key();
			if(entry.kind != instruction_kind && !entities.contains(key.section(':', 0, 0)))
			{
				if(!entry.instruction.trimmed().isEmpty())
				{
					it.value().kind = instruction_kind;
					it.value().active = false;
					++it;
					continue;
				}
				it = changes.erase(it);
				continue;
			}
			++it;
		}
		order.removeIf([&](const QString &id) { return !changes.contains(id); });
		const auto previous = std::exchange(table_status, std::move(statuses));
		const auto previous_drafts = std::exchange(column_drafts, std::move(drafts));
		for(auto it = live_tables.cbegin(); it != live_tables.cend(); ++it)
			if(previous.value(it.key()) != table_status.value(it.key()) ||
			   previous_drafts.value(it.key()) != column_drafts.value(it.key()))
				it.value()->setModified(true);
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
			if(entry.created_at.isValid())
				xml.writeAttribute("created-at", entry.created_at.toString(timestamp_format));
			if(entry.instruction_changed_at.isValid())
				xml.writeAttribute("instruction-changed-at", entry.instruction_changed_at.toString(timestamp_format));
			if(!entry.before.isEmpty())
				xml.writeAttribute("before", entry.before);
			if(!entry.after.isEmpty())
				xml.writeAttribute("after", entry.after);
			if(entry.kind == instruction_kind && !entry.table.isEmpty())
				xml.writeAttribute("table", entry.table);
			if(entry.kind == instruction_kind && !entry.object.isEmpty())
				xml.writeAttribute("object", entry.object);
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
		const auto created_at = registerMinute(QDateTime::fromString(attributes.value("created-at").toString(), Qt::ISODate));
		const auto instruction_changed_at =
			registerMinute(QDateTime::fromString(attributes.value("instruction-changed-at").toString(), Qt::ISODate));
		auto note = xml.readElementText();
		if(id.isEmpty() || position <= 0 || sequence.contains(position) || changes.contains(id))
		{
			xml.raiseError(tr("Invalid or duplicate migration operation."));
			return;
		}
		sequence.insert(position, id);
		changes.insert(id, {id, kind, attributes.hasAttribute("table") ? attributes.value("table").toString() : table,
							 attributes.hasAttribute("object") ? attributes.value("object").toString() : object,
							 before, after, note, active, created_at, instruction_changed_at});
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
	data->scanStandalone(true);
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
			if(xml.name() == QLatin1String("declaration"))
			{
				Member member;
				member.id = xml.attributes().value("id").toString();
				member.type = memberType(xml.attributes().value("type").toString());
				const auto name = xml.attributes().value("name").toString();
				while(xml.readNextStartElement())
				{
					if(xml.name() == QLatin1String("original"))
						member.original = readState(xml);
					else if(xml.name() == QLatin1String("current"))
						member.current = readState(xml);
					else if(xml.name() == QLatin1String("operation"))
						data->readOperation(xml, {}, name, sequence);
					else
						xml.skipCurrentElement();
				}
				data->standalone.append(member);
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
			entry.draft = entry.is_new && attributes.value("draft") == QLatin1String("true");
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
				else if(tag == QLatin1String("column") || tag == QLatin1String("constraint") ||
						 tag == QLatin1String("index") || tag == QLatin1String("trigger"))
				{
					Member member;
					member.type = memberType(tag.toString());
					member.id = xml.attributes().value("id").toString();
					member.present = xml.attributes().value("deleted") != QLatin1String("true");
					member.draft = member.type == ObjectType::Column && xml.attributes().value("draft") == QLatin1String("true");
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
						if(auto *object = live->getObject(member.current.name, member.type))
							member.object_id = object->getObjectId();
					entry.members.append(member);
				}
				else
					xml.skipCurrentElement();
			}
			repairLegacyIdentity(entry);
			entry.members.removeIf([](const Member &member) {
				return member.type == ObjectType::Column && (Mdm::isAuditColumn(member.current.name) || Mdm::isAuditColumn(member.original.name));
			});
			if(entry.is_new && live)
				data->update(entry, live, false);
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
	data->scanStandalone(true);
	data->updateEntries();
}

QByteArray Mdm::ChangeRegister::save()
{
	if(!data->enabled)
		return {};
	refresh();
	return serialise(false);
}

QByteArray Mdm::ChangeRegister::previewState() const
{
	return serialise(true);
}

QByteArray Mdm::ChangeRegister::serialise(bool include_baseline) const
{
	if(!data->enabled || (!include_baseline && data->order.isEmpty()))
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
		if(!include_baseline && !operation_entities.contains(table.id) &&
		   std::none_of(table.members.cbegin(), table.members.cend(), [&](const Member &member) {
			   return operation_entities.contains(member.id);
		   }))
			continue;
		xml.writeStartElement("table");
		xml.writeAttribute("id", table.id);
		xml.writeAttribute("name", table.is_new ? table.name : table.original_name);
		xml.writeAttribute("is-new", table.is_new ? "true" : "false");
		if(table.is_new && table.draft)
			xml.writeAttribute("draft", "true");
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
			if(!include_baseline && table.is_new && !operation_entities.contains(member.id))
				continue;
			xml.writeStartElement(memberTag(member.type));
			xml.writeAttribute("id", member.id);
			xml.writeAttribute("name", member.original.name.isEmpty() ? member.current.name : member.original.name);
			xml.writeAttribute("deleted", member.present ? "false" : "true");
			if(member.type == ObjectType::Column && member.draft && member.original.name.isEmpty())
				xml.writeAttribute("draft", "true");
			writeState(xml, "original", member.original);
			writeState(xml, "current", member.current);
			data->writeOperations(xml, member.id);
			xml.writeEndElement();
		}
		xml.writeEndElement();
	}
	for(const auto &member : data->standalone)
		if(include_baseline || operation_entities.contains(member.id))
		{
			xml.writeStartElement("declaration");
			xml.writeAttribute("id", member.id);
			xml.writeAttribute("type", memberTag(member.type));
			xml.writeAttribute("name", member.original.name.isEmpty() ? member.current.name : member.original.name);
			writeState(xml, "original", member.original);
			writeState(xml, "current", member.current);
			data->writeOperations(xml, member.id);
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
	data->scanStandalone(false);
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
			for(auto *object : table->getObjects())
				object->setCodeInvalidated(true);
			table->setCodeInvalidated(true);
			data->update(entry, table, false);
			entry.deleted_definition = table->getSourceCode(SchemaParser::XmlCode);
			entry.deleted_dependencies.clear();
			std::vector<Constraint *> keys;
			table->getForeignKeys(keys);
			for(auto *key : keys)
				entry.deleted_dependencies.append(key->getSourceCode(SchemaParser::XmlCode));
			for(auto type : {ObjectType::Index, ObjectType::Trigger, ObjectType::Rule, ObjectType::Policy})
				for(auto *object : *table->getObjectList(type))
					if(!object->isAddedByRelationship())
						entry.deleted_dependencies.append(object->getSourceCode(SchemaParser::XmlCode));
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

QString Mdm::migrationTableStatusLabel(MigrationTableStatus status)
{
	switch(status)
	{
		case MigrationTableStatus::New: return tr("New");
		case MigrationTableStatus::Draft: return tr("Draft");
		case MigrationTableStatus::InheritedDraft: return tr("↳ Draft");
		case MigrationTableStatus::Existing: return {};
	}
	return {};
}

Mdm::MigrationTableStatus Mdm::ChangeRegister::tableStatus(Table *table) const
{
	return table ? data->table_status.value(table->getObjectId()) : MigrationTableStatus::Existing;
}

QHash<unsigned, bool> Mdm::ChangeRegister::columnDrafts(Table *table) const
{
	return table ? data->column_drafts.value(table->getObjectId()) : QHash<unsigned, bool>();
}

QString Mdm::ChangeRegister::toggleColumnDraft(Column *column)
{
	auto *table = column ? dynamic_cast<Table *>(column->getParentTable()) : nullptr;
	if(!table || table->getDatabase() != data->model || data->model->isProtected() ||
	   table->isProtected() || table->getSchema()->isProtected() || column->isProtected())
		return tr("This column cannot be edited.");
	refresh();
	const auto drafts = columnDrafts(table);
	const auto id = column->getObjectId();
	if(!drafts.contains(id))
		return tr("Only a new column can be marked as a draft.");
	for(auto &state : data->tables)
		if(state.object_id == table->getObjectId())
			for(auto &member : state.members)
				if(member.type == ObjectType::Column && member.object_id == id)
				{
					member.draft = !member.draft;
					data->updateEntries();
					return {};
				}
	return tr("Only a new column can be marked as a draft.");
}

QString Mdm::ChangeRegister::toggleTableDraft(Table *table)
{
	if(!table || table->getDatabase() != data->model || data->model->isProtected() ||
	   table->isProtected() || table->getSchema()->isProtected())
		return tr("This table cannot be edited.");
	refresh();
	auto entry = std::find_if(data->tables.begin(), data->tables.end(), [table](const TableState &state) {
		return state.object_id == table->getObjectId() && state.is_new && !state.deleted;
	});
	if(entry == data->tables.end())
		return tr("Only a new table can be marked as a draft.");
	if(!entry->draft)
		for(auto *object : *data->model->getObjectList(ObjectType::Table))
		{
			auto *descendant = static_cast<Table *>(object);
			if(tableStatus(descendant) == MigrationTableStatus::Existing && namespaceDescendant(descendant, table))
				return tr("Cannot mark %1 as a draft. The existing table %2 belongs to its namespace.")
					.arg(table->getSignature(), descendant->getSignature());
		}
	entry->draft = !entry->draft;
	data->updateEntries();
	return {};
}

QString Mdm::ChangeRegister::addInstruction(const QString &instruction)
{
	const auto id = data->newId() + ':' + instruction_kind;
	const auto now = registerMinute(QDateTime::currentDateTimeUtc());
	data->changes.insert(id, {id, instruction_kind, {}, {}, {}, {}, instruction, true,
							 now, instruction.isEmpty() ? QDateTime() : now});
	data->order.append(id);
	return id;
}

void Mdm::ChangeRegister::setInstruction(const QString &id, const QString &instruction)
{
	if(auto entry = data->changes.find(id); entry != data->changes.end() && entry->instruction != instruction)
	{
		entry->instruction = instruction;
		entry->instruction_changed_at = registerMinute(QDateTime::currentDateTimeUtc());
	}
}

void Mdm::ChangeRegister::removeInstruction(const QString &id)
{
	if(data->changes.value(id).kind == instruction_kind)
	{
		data->changes.remove(id);
		data->order.removeAll(id);
	}
}

void Mdm::ChangeRegister::clearInstruction(const QString &id)
{
	if(data->changes.value(id).kind == instruction_kind)
		removeInstruction(id);
	else
		setInstruction(id, {});
}

void Mdm::ChangeRegister::move(const QString &id, const QString &relative_to)
{
	const auto current = data->order.indexOf(id);
	const auto target = data->order.indexOf(relative_to);
	if(current >= 0 && target >= 0 && current != target)
		data->order.move(current, target);
}

bool Mdm::ChangeRegister::canRestoreTable(const QString &id) const
{
	const auto change = data->changes.value(id);
	return change.active && change.kind == QStringLiteral("delete-table") &&
		   !change.before.endsWith("_l") && !change.before.endsWith("_l\"");
}

Table *Mdm::ChangeRegister::restoreTable(const QString &id, OperationList *operations)
{
	if(!canRestoreTable(id))
		return nullptr;
	auto entry = std::find_if(data->tables.begin(), data->tables.end(), [&](const TableState &state) {
		return state.id == id.section(':', 0, 0) && state.deleted && !state.is_new;
	});
	if(entry == data->tables.end())
		return nullptr;

	auto *model = data->model;
	auto *parser = model->getXMLParser();
	const auto restore_definition = [&](const TableState &state) {
		if(model->getObject(state.name, {ObjectType::Table, ObjectType::ForeignTable, ObjectType::View, ObjectType::Sequence}))
			throw Exception(tr("A relation named %1 already exists.").arg(state.name),
							ErrorCode::AsgDuplicatedObject, PGM_FUNC, PGM_FILE, PGM_LINE);
		parser->restartParser();
		parser->loadXMLBuffer(state.deleted_definition);
		return std::unique_ptr<Table>(model->createTable());
	};
	const auto restore_dependencies = [&](const TableState &state, Table *table) {
		for(const auto &definition : state.deleted_dependencies)
		{
			parser->restartParser();
			parser->loadXMLBuffer(rebindColumnNames(definition, table, state.members));
			const auto type = parser->getElementName();
			if(type == QLatin1String("constraint"))
			{
				auto key = std::unique_ptr<Constraint>(model->createConstraint(table));
				table->addConstraint(key.get());
				key.release();
			}
			else if(type == QLatin1String("index"))
				model->createIndex(table);
			else if(type == QLatin1String("trigger"))
				model->createTrigger(table);
			else if(type == QLatin1String("rule"))
				model->createRule();
			else if(type == QLatin1String("policy"))
				model->createPolicy();
		}
	};
	const auto reattach = [](TableState &state, Table *table) {
		state.object_id = table->getObjectId();
		state.deleted = false;
		for(auto &member : state.members)
			if(member.present)
				if(auto *object = table->getObject(member.current.name, member.type))
					member.object_id = object->getObjectId();
	};

	auto main = restore_definition(*entry);
	std::unique_ptr<Table> extension;
	auto language = data->tables.end();
	if(Mdm::canTranslate(main.get()))
	{
		const auto signature = main->getSchema()->getName(true) + '.' +
			BaseObject::formatName(Mdm::translationTableName(main->getName()));
		language = std::find_if(data->tables.begin(), data->tables.end(), [&](const TableState &state) {
			return state.deleted && !state.is_new && state.name == signature;
		});
		if(language != data->tables.end())
			extension = restore_definition(*language);
	}

	try
	{
		model->addTable(main.get());
		restore_dependencies(*entry, main.get());
		model->updateTableFKRelationships(main.get());

		if(extension)
		{
			model->addTable(extension.get());
			restore_dependencies(*language, extension.get());
			if(!Mdm::translationOwner(extension.get()))
			{
				const auto mnemonic = Mdm::describe(main.get())->fullMnemonic();
				if(auto *column = extension->getColumn(mnemonic + "__"))
					Mdm::addTranslationOwnerKey(model, extension.get(), main.get(), column);
			}
			if(Mdm::translationOwner(extension.get()) != main.get())
				throw Exception(tr("Could not restore the language extension %1 for %2.")
					.arg(language->name, entry->name), ErrorCode::AsgObjectInvalidDefinition, PGM_FUNC, PGM_FILE, PGM_LINE);
			model->updateTableFKRelationships(extension.get());
		}
	}
	catch(...)
	{
		for(auto *table : {extension.get(), main.get()})
			if(table && model->getTable(table->getSignature()) == table)
				model->removeTable(table);
		throw;
	}

	if(operations)
	{
		operations->registerObject(main.get(), Operation::ObjCreated);
		if(extension)
			operations->registerObject(extension.get(), Operation::ObjCreated);
	}
	if(extension)
		reattach(*language, extension.release());
	auto *table = main.release();
	reattach(*entry, table);
	refresh(true);
	return table;
}

bool Mdm::ChangeRegister::canRevert(const QString &id) const
{
	const auto change = data->changes.value(id);
	return change.active && (canRestoreTable(id) || change.kind == "rename-table" ||
		change.kind == "delete-column" || change.kind == "rename-column" || change.kind == "delete-constraint" || change.kind == "delete-index" ||
		change.kind == "change-type" || change.kind == "change-type-parameters" ||
		change.kind == "change-not-null" || change.kind == "change-default" ||
		change.kind == "change-generated-expression" || change.kind == "change-identity");
}

Table *Mdm::ChangeRegister::revert(const QString &id, OperationList *operations,
	const std::function<void(Table *, const QString &, const QString &)> &rename_module)
{
	if(!canRevert(id))
		return nullptr;
	const auto kind = data->changes.value(id).kind;
	if(kind == "delete-table")
		return restoreTable(id, operations);

	const auto entity = id.section(':', 0, 0);
	for(auto &state : data->tables)
	{
		if(state.deleted || state.is_new)
			continue;
		auto *table = data->model->getTable(state.name);
		if(!table || table->isProtected() || table->getSchema()->isProtected() || data->model->isProtected())
			continue;
		const auto require_free = [](BaseObject *occupant, const QString &name) {
			if(occupant)
				throw Exception(tr("The name %1 is already in use.").arg(name),
					ErrorCode::AsgDuplicatedObject, PGM_FUNC, PGM_FILE, PGM_LINE);
		};
		if(kind == "rename-table" && state.id == entity)
		{
			require_free(data->model->getObject(state.original_name,
				{ObjectType::Table, ObjectType::View, ObjectType::ForeignTable, ObjectType::Sequence}), state.original_name);
			const auto schema_prefix = table->getSchema()->getName(true) + '.';
			auto name = state.original_name.mid(schema_prefix.size());
			if(name.startsWith('"') && name.endsWith('"'))
				name = name.mid(1, name.size() - 2).replace("\"\"", "\"");
			if(rename_module && Mdm::describe(table))
				rename_module(table, name, originalKeyName(table).chopped(1));
			else
			{
				if(operations)
					operations->registerObject(table, Operation::ObjModified);
				table->setName(name);
			}
			refresh(true);
			return table;
		}

		auto member = std::find_if(state.members.begin(), state.members.end(), [&](const Member &item) { return item.id == entity; });
		if(member == state.members.end())
			continue;
		const auto &original = member->original, &current = member->current;
		const auto allocation = [](Column *column, const MemberState &definition) {
			if(definition.identity.isEmpty())
			{
				column->setDefaultValue(definition.definition);
				column->setGenerated(definition.generated);
			}
			else
				column->setIdentityType(IdentityType(definition.identity));
		};
		auto *parser = data->model->getXMLParser();
		Column *restored_column = nullptr;
		if(kind == "delete-column")
		{
			require_free(table->getColumn(current.name), current.name);
			// A managed FK is recovered by restoring its column and resolving the target module.
			static const QRegularExpression reference(QStringLiteral("^((?:[a-z][a-z0-9]{2})+)_(?:_)?(?:[a-z][a-zA-Z0-9]*)?$"));
			const auto link = reference.match(current.name);
			if(link.hasMatch() && Mdm::describe(table))
			{
				const auto target_id = link.captured(1);
				auto target_type = PgSqlType::parseString(current.type);
				const auto compatible = [&](Table *target) {
					const auto module = Mdm::describe(target);
					if(!module || Mdm::isNamespace(target) || module->fullMnemonic() != target_id)
						return false;
					auto type = module->key->getType();
					return target_type.isEquivalentTo(type.isSerialType() ? type.getAliasType() : type);
				};
				int local = 0, elsewhere = 0;
				for(auto *object : *data->model->getObjectList(ObjectType::Table))
					if(auto *target = static_cast<Table *>(object); compatible(target))
						++(target->getSchema() == table->getSchema() ? local : elsewhere);
				if(!local && !elsewhere)
				{
					QStringList candidates;
					const auto schema_prefix = table->getSchema()->getName(true) + '.';
					for(const auto &candidate : data->tables)
						if(candidate.deleted && candidate.name.startsWith(schema_prefix) &&
							deletedTableKeyName(candidate.original_name) == target_id + '_')
							candidates << candidate.id + ":delete-table";
					if(candidates.size() == 1 && restoreTable(candidates.front(), operations))
						return revert(id, operations, rename_module);
				}
				if((local ? local : elsewhere) != 1)
					throw Exception(tr("A unique compatible foreign key target is required to restore %1.").arg(current.name),
						ErrorCode::AsgObjectInvalidDefinition, PGM_FUNC, PGM_FILE, PGM_LINE);
			}
			std::unique_ptr<Column> column;
			if(!current.column_xml.isEmpty())
			{
				parser->restartParser();
				parser->loadXMLBuffer(current.column_xml);
				column.reset(data->model->createColumn());
				const auto stored = snapshot(column.get());
				if(stored.identity != current.identity && column->isIdentity())
					column->setIdentityType(IdentityType::Null);
				if(stored.name != current.name)
					column->setName(current.name);
				if(stored.type != current.type)
					column->setType(PgSqlType::parseString(current.type));
				if(stored.identity != current.identity || stored.definition != current.definition ||
					stored.generated != current.generated)
					allocation(column.get(), current);
				column->setNotNull(current.required);
			}
			else
			{
				column = std::make_unique<Column>();
				column->setName(current.name);
				column->setType(PgSqlType::parseString(current.type));
				column->setNotNull(current.required);
				allocation(column.get(), current);
			}
			table->addColumn(column.get());
			member->object_id = column->getObjectId();
			restored_column = column.release();
		}
		else if(kind == "delete-constraint" || kind == "delete-index")
		{
			require_free(table->getObject(current.name, member->type), current.name);
			auto definition = current.definition;
			const auto tag = '<' + memberTag(member->type);
			const auto opening = definition.indexOf(tag);
			definition.insert(opening + tag.size(),
				" name=\"" + current.name.toHtmlEscaped() + '"');
			parser->restartParser();
			parser->loadXMLBuffer(rebindColumnNames(definition, table, state.members));
			TableObject *restored = nullptr;
			if(member->type == ObjectType::Constraint)
			{
				auto constraint = std::unique_ptr<Constraint>(data->model->createConstraint(table));
				table->addConstraint(constraint.get());
				restored = constraint.release();
			}
			else
				restored = data->model->createIndex(table);
			member->object_id = restored->getObjectId();
			if(operations)
				operations->registerObject(restored, Operation::ObjCreated, -1, table);
		}
		else if(auto *column = table->getColumn(current.name); column && !column->isProtected())
		{
			const bool rename_or_type = kind == "rename-column" || kind == "change-type" || kind == "change-type-parameters";
			if(auto *owner = rename_or_type ? Mdm::translationOwner(table) : nullptr)
				for(const auto &candidate : data->tables)
					if(candidate.object_id == owner->getObjectId() && !candidate.deleted)
						for(const auto &field : candidate.members)
							if(field.type == ObjectType::Column && field.present && field.current.name == current.name &&
								canRevert(field.id + ':' + kind))
								return revert(field.id + ':' + kind, operations, rename_module);
			auto *extension = rename_or_type ? Mdm::languageExtensionOf(table) : nullptr;
			auto *translated = extension ? extension->getColumn(current.name) : nullptr;
			if(translated && (translated->isProtected() || extension->isProtected()))
				throw Exception(tr("The translated column %1 is protected.").arg(current.name),
					ErrorCode::RemProtectedObject, PGM_FUNC, PGM_FILE, PGM_LINE);
			const auto edit_columns = [&](const auto &apply) {
				if(operations)
					operations->registerObject(column, Operation::ObjModified, -1, table);
				apply(column);
				if(translated)
				{
					if(operations)
						operations->registerObject(translated, Operation::ObjModified, -1, extension);
					apply(translated);
					extension->resetHashCode();
					extension->setModified(true);
				}
			};
			if(kind == "rename-column")
			{
				require_free(table->getColumn(original.name), original.name);
				if(translated)
					require_free(extension->getColumn(original.name), original.name);
				edit_columns([&](Column *field) { field->setName(original.name); });
			}
			else if(kind == "change-type" || kind == "change-type-parameters")
			{
				const auto type = PgSqlType::parseString(original.type);
				edit_columns([&](Column *field) { field->setType(type); });
			}
			else if(kind == "change-not-null")
				edit_columns([&](Column *field) { field->setNotNull(original.required); });
			else
				edit_columns([&](Column *field) { allocation(field, original); });
		}
		else
			return nullptr;

		table->resetHashCode();
		table->setModified(true);
		refresh(true);
		if(operations && restored_column)
			operations->registerObject(restored_column, Operation::ObjCreated, -1, table);
		return table;
	}
	return nullptr;
}

void Mdm::ChangeRegister::clear()
{
	data->tables.clear();
	data->standalone.clear();
	data->order.clear();
	data->changes.clear();
	for(auto *object : *data->model->getObjectList(ObjectType::Table))
		if(!Mdm::isExternal(object))
			data->tables.append(data->start(static_cast<Table *>(object), false));
	data->scanStandalone(true);
	data->updateEntries();
}

bool Mdm::ChangeRegister::keepWhenRemoved(Table *table)
{
	for(auto &entry : data->tables)
		if(entry.object_id == table->getObjectId())
		{
			if(entry.is_new)
				return true;
			const bool changed = std::any_of(data->changes.cbegin(), data->changes.cend(), [&](const MigrationEntry &operation) {
				return operation.active && operation.table == entry.original_name;
			});
			if(changed)
			{
				entry.is_new = true;
				entry.original_name.clear();
				entry.original_definition.clear();
				for(auto &member : entry.members)
					member.original = {};
			}
			return changed;
		}
	return false;
}

QString Mdm::ChangeRegister::originalTableName(Table *table) const
{
	for(const auto &entry : data->tables)
		if(entry.object_id == table->getObjectId() && !entry.is_new)
			return entry.original_name;
	return table->getSignature();
}

QString Mdm::ChangeRegister::originalKeyName(Table *table) const
{
	auto *key = table->getPrimaryKey()->getColumn(0, Constraint::SourceCols);
	for(const auto &entry : data->tables)
		if(entry.object_id == table->getObjectId() && !entry.is_new)
			for(const auto &member : entry.members)
				if(member.object_id == key->getObjectId() && !member.original.name.isEmpty())
					return member.original.name;
	return key->getName();
}

bool Mdm::ChangeRegister::isDeletedInDraft(const QString &name) const
{
	return std::any_of(data->tables.cbegin(), data->tables.cend(), [&](const TableState &entry) {
		return entry.deleted && entry.original_name == name;
	});
}

QString Mdm::ChangeRegister::deletedTableKeyName(const QString &name) const
{
	for(const auto &table : data->tables)
		if(table.deleted && table.original_name == name)
		{
			QXmlStreamReader xml(table.original_definition);
			if(!xml.readNextStartElement())
				return {};
			while(xml.readNextStartElement())
			{
				if(xml.name() != QLatin1String("constraint") || xml.attributes().value("type") != QLatin1String("pk-constr"))
				{
					xml.skipCurrentElement();
					continue;
				}
				while(xml.readNextStartElement())
				{
					if(xml.name() == QLatin1String("columns") && xml.attributes().value("ref-type") == QLatin1String("src-columns"))
					{
						const auto columns = xml.attributes().value("names").toString();
						return columns.contains(',') ? QString() : columns;
					}
					xml.skipCurrentElement();
				}
			}
		}
	return {};
}

void Mdm::ChangeRegister::acceptProjectedTableDeletion(const QString &name)
{
	data->tables.removeIf([&](const TableState &table) {
		return table.original_name == name && (table.deleted || !data->model->getTable(table.name));
	});
	data->updateEntries();
}

void Mdm::ChangeRegister::rebaseColumns(Table *live, Table *projected, QStringList &actions, QStringList *warnings)
{
	auto entry = std::find_if(data->tables.begin(), data->tables.end(), [&](const TableState &item) {
		return (live && item.object_id == live->getObjectId()) ||
			   (!live && item.deleted && item.original_name == projected->getSignature());
	});
	if(entry == data->tables.end())
		return;
	std::unique_ptr<Table> deleted;
	QStringList preserved_dependencies;
	if(!live)
	{
		auto *parser = data->model->getXMLParser();
		parser->restartParser();
		parser->loadXMLBuffer(entry->deleted_definition);
		deleted.reset(data->model->createTable());
		for(const auto &definition : entry->deleted_dependencies)
		{
			parser->restartParser();
			parser->loadXMLBuffer(rebindColumnNames(definition, deleted.get(), entry->members));
			if(parser->getElementName() == QLatin1String("index"))
				data->model->createIndex(deleted.get());
			else if(parser->getElementName() == QLatin1String("trigger"))
				data->model->createTrigger(deleted.get());
			else
				preserved_dependencies << definition;
		}
		live = deleted.get();
		for(auto &member : entry->members)
			if(member.present)
				if(auto *object = live->getObject(member.current.name, member.type))
					member.object_id = object->getObjectId();
	}
	const bool was_new = entry->is_new;

	for(auto &member : entry->members)
	{
		if(member.type != ObjectType::Column || !member.present || member.original.name.isEmpty() ||
		   member.original.name == member.current.name || !projected->getColumn(member.original.name) ||
		   !projected->getColumn(member.current.name))
			continue;
		auto *column = live->getColumn(member.current.name);
		if(!column || live->getColumn(member.original.name) ||
		   column == live->getPrimaryKey()->getColumn(0, Constraint::SourceCols))
			throw Exception(tr("Could not restore the original column %1.%2 while resolving the rename.")
							.arg(entry->name, member.original.name), ErrorCode::AsgDuplicatedObject, PGM_FUNC, PGM_FILE, PGM_LINE);
		if(warnings)
			warnings->append(tr("Canceled the rename of %1.%2 to %3 because both columns exist in the projection.")
							 .arg(entry->name, member.original.name, member.current.name));
		column->setName(member.original.name);
		member.current.name = member.original.name;
	}

	// Drop superseded declarations before removing the columns they reference.
	QHash<QString, TableObject *> detached;
	const auto release_detached = qScopeGuard([&] { qDeleteAll(detached); });
	for(auto &member : entry->members)
	{
		if(member.type == ObjectType::Column || !member.present || member.original.name.isEmpty() ||
		   member.original.name != member.current.name || member.original.definition != member.current.definition)
			continue;
		auto *actual = dynamic_cast<TableObject *>(live->getObject(member.current.name, member.type));
		auto *target = projected->getObject(member.original.name, member.type);
		if(actual && (!target || snapshot(target).definition != member.original.definition))
		{
			live->removeObject(actual);
			detached.insert(member.id, actual);
		}
	}

	QSet<QString> matched;
	QSet<QString> projected_originals;
	for(const auto &member : entry->members)
		if(member.type == ObjectType::Column && !member.original.name.isEmpty() && projected->getColumn(member.original.name))
			projected_originals.insert(member.original.name);
	for(auto &member : entry->members)
	{
		if(member.type != ObjectType::Column)
			continue;
		const auto baseline_name = member.original.name.isEmpty() ? member.current.name : member.original.name;
		Column *actual = nullptr;
		if(live && member.present)
			for(auto *object : *live->getObjectList(ObjectType::Column))
				if(object->getObjectId() == member.object_id)
				{
					actual = static_cast<Column *>(object);
					break;
				}
		auto *projection_column = projected->getColumn(baseline_name);
		if(projection_column && member.original.name.isEmpty() && projected_originals.contains(baseline_name))
			projection_column = nullptr;
		if(actual && actual == live->getPrimaryKey()->getColumn(0, Constraint::SourceCols))
			projection_column = projected->getPrimaryKey()->getColumn(0, Constraint::SourceCols);
		else if(!projection_column && baseline_name != member.current.name &&
				!projected_originals.contains(member.current.name) && !matched.contains(member.current.name))
			projection_column = projected->getColumn(member.current.name);
		if(!projection_column)
		{
			if(!member.original.name.isEmpty())
			{
				auto *column = actual;
				const auto &before = member.original;
				const auto &after = member.current;
				const bool changed = before.name != after.name || before.type != after.type ||
									 before.required != after.required || before.definition != after.definition ||
									 before.generated != after.generated || before.identity != after.identity;
				if(column && !changed)
				{
					for(auto *reference : column->getReferences())
						if(auto *key = dynamic_cast<Constraint *>(reference); key && key->getParentTable() == live &&
						   (key->getConstraintType() == ConstraintType::ForeignKey || isManagedConstraintName(live, key->getName())))
							live->removeObject(key);
					for(auto *reference : column->getReferences())
						if(auto *index = dynamic_cast<Index *>(reference); index && index->getParentTable() == live && index->getName().endsWith("_f"))
							live->removeObject(index);
					if(column->getReferences().empty())
					{
						live->removeObject(column);
						member.present = false;
					}
					else if(warnings)
						warnings->append(tr("Kept column %1.%2 as a new declaration because the draft still references it.")
									 .arg(entry->name, baseline_name));
				}
				member.original = {};
				actions.append(tr("Rebased removed column %1.%2.").arg(entry->name, baseline_name));
			}
			continue;
		}
		matched.insert(projection_column->getName());
		const auto before = member.original;
		const auto after = member.current;
		const auto projected_state = snapshot(projection_column);
		const bool has_intent = !before.name.isEmpty() || was_new;
		member.original = projected_state;
		member.draft = false;
		if(auto *column = actual)
		{
			if(has_intent && !was_new)
			{
				if(before.identity == after.identity && projected_state.identity.isEmpty() && column->isIdentity())
					column->setIdentityType(IdentityType::Null);
				if(before.type == after.type)
					column->setType(projection_column->getType());
				if(before.required == after.required)
					column->setNotNull(projected_state.required);
				if(before.definition == after.definition && before.generated == after.generated &&
				   !column->isIdentity() && !column->getSequence())
				{
					column->setDefaultValue(projected_state.definition);
					column->setGenerated(projected_state.generated);
				}
				if(before.identity == after.identity && !projected_state.identity.isEmpty())
					column->setIdentityType(projection_column->getIdentityType());
			}
			member.current = snapshot(column);
		}
		else if(has_intent && !was_new)
		{
			// A pending deletion keeps its pre-deletion edits while adopting untouched projected properties.
			auto &desired = member.current;
			if(before.name == after.name)
				desired.name = projected_state.name;
			if(before.type == after.type)
			{
				desired.type = projected_state.type;
				desired.base_type = projected_state.base_type;
			}
			if(before.required == after.required)
				desired.required = projected_state.required;
			if(before.definition == after.definition && before.generated == after.generated)
			{
				desired.definition = projected_state.definition;
				desired.generated = projected_state.generated;
			}
			if(before.identity == after.identity)
				desired.identity = projected_state.identity;
		}
		if(before.type != projected_state.type || before.required != projected_state.required ||
		   before.definition != projected_state.definition || before.generated != projected_state.generated ||
		   before.name != projected_state.name || before.identity != projected_state.identity)
			actions.append(tr("Updated baseline for %1.%2 (%3 -> %4; draft %5).")
						   .arg(entry->name, baseline_name, before.type, projected_state.type, member.current.type));
	}

	for(auto *object : *projected->getObjectList(ObjectType::Column))
	{
		auto *source = static_cast<Column *>(object);
		if(matched.contains(source->getName()) || !live)
			continue;
		const bool audit = Mdm::isAuditColumn(source->getName());
		if(audit && live->getColumn(source->getName()))
			continue;
		if(live->getColumn(source->getName()))
			throw Exception(tr("A projected column conflicts with %1.%2.").arg(entry->name, source->getName()),
							ErrorCode::AsgDuplicatedObject, PGM_FUNC, PGM_FILE, PGM_LINE);
		auto copy = std::make_unique<Column>();
		copy->setName(source->getName());
		copy->setType(source->getType());
		copy->setNotNull(source->isNotNull());
		copy->setDefaultValue(source->getDefaultValue());
		copy->setGenerated(source->isGenerated());
		if(source->isIdentity())
			copy->setIdentityType(source->getIdentityType());
		live->addColumn(copy.get());
		const auto state = snapshot(copy.get());
		if(!audit)
			entry->members.append(Member{data->newId(), ObjectType::Column, copy->getObjectId(), state, state, true});
		copy.release();
		actions.append(tr("Added projected column %1.%2.").arg(entry->name, state.name));
	}
	auto copyIntoLive = [&](TableObject *source) -> TableObject * {
		auto *parser = data->model->getXMLParser();
		parser->restartParser();
		parser->loadXMLBuffer(rebindColumnNames(source->getSourceCode(SchemaParser::XmlCode), live, entry->members));
		if(source->getObjectType() == ObjectType::Constraint)
		{
			auto copy = std::unique_ptr<Constraint>(data->model->createConstraint(live));
			live->addConstraint(copy.get());
			return copy.release();
		}
		if(source->getObjectType() == ObjectType::Index)
			return data->model->createIndex(live);
		return data->model->createTrigger(live);
	};

	QSet<TableObject *> bound;
	for(auto &member : entry->members)
	{
		const auto type = member.type;
		if(type == ObjectType::Column)
			continue;
		const auto before = member.original;
		const auto after = member.current;
		const auto name = before.name.isEmpty() ? after.name : before.name;
		auto *actual = member.present ? dynamic_cast<TableObject *>(live->getObject(after.name, type)) : nullptr;
		auto *projection_object = dynamic_cast<TableObject *>(projected->getObject(name, type));
		if(member.present && name != after.name)
		{
			auto *renamed = dynamic_cast<TableObject *>(projected->getObject(after.name, type));
			if(!projection_object)
				projection_object = renamed;
			else if(renamed && actual)
			{
				if(live->getObject(name, type))
					throw Exception(tr("A declaration already occupies the original name %1.%2.").arg(entry->name, name),
									ErrorCode::AsgDuplicatedObject, PGM_FUNC, PGM_FILE, PGM_LINE);
				actual->setName(name);
				member.current = snapshot(actual);
				if(warnings)
					warnings->append(tr("Canceled the rename of %1.%2 to %3 because both declarations exist in the projection.")
									 .arg(entry->name, name, after.name));
			}
		}
		if(!projection_object && before.name.isEmpty() && member.present)
		{
			QList<TableObject *> equivalent;
			for(auto *candidate : *projected->getObjectList(type))
				if(!bound.contains(candidate) && snapshot(candidate).definition == after.definition)
					equivalent.append(candidate);
			if(equivalent.size() == 1)
				projection_object = equivalent.first();
			else if(equivalent.size() > 1 && warnings)
				warnings->append(tr("Several projected declarations match %1.%2. Review the pending addition.").arg(entry->name, name));
		}
		const bool unchanged = !before.name.isEmpty() && before.name == after.name &&
							   before.definition == after.definition && member.present;
		if(!projection_object)
		{
			if(unchanged)
			{
				if(actual)
					live->removeObject(actual);
				delete detached.take(member.id);
				member.present = false;
				actions.append(tr("Removed projected %1 %2.%3.").arg(memberTag(type), entry->name, name));
			}
			member.original = {};
			continue;
		}
		if(bound.contains(projection_object))
			throw Exception(tr("Several draft declarations match %1.%2.").arg(entry->name, projection_object->getName()),
							ErrorCode::AsgDuplicatedObject, PGM_FUNC, PGM_FILE, PGM_LINE);
		bound.insert(projection_object);
		member.original = snapshot(projection_object);
		if(unchanged && before.definition != member.original.definition)
		{
			auto *previous = detached.take(member.id);
			if(actual)
			{
				live->removeObject(actual);
				previous = actual;
			}
			try
			{
				auto *copy = copyIntoLive(projection_object);
				member.object_id = copy->getObjectId();
				member.current = snapshot(copy);
				delete previous;
			}
			catch(...)
			{
				if(previous)
					live->addObject(previous);
				member.original = before;
				throw;
			}
		}
		if(before.name != member.original.name || before.definition != member.original.definition)
			actions.append(tr("Rebased %1 %2.%3.").arg(memberTag(type), entry->name, name));
	}
	for(auto *source : trackedMembers(projected))
		if(source->getObjectType() != ObjectType::Column && !bound.contains(source))
		{
			if(live->getObject(source->getName(), source->getObjectType()))
				throw Exception(tr("Declaration %1 conflicts with the projected definition.").arg(source->getName()),
								ErrorCode::AsgDuplicatedObject, PGM_FUNC, PGM_FILE, PGM_LINE);
			auto *copy = copyIntoLive(source);
			const auto state = snapshot(copy);
			entry->members.append(Member{data->newId(), copy->getObjectType(), copy->getObjectId(), state, state, true});
			actions.append(tr("Added projected %1 %2.%3.").arg(memberTag(copy->getObjectType()), entry->name, state.name));
		}

	QHash<QString, unsigned> projected_positions;
	for(unsigned i = 0; i < projected->getColumnCount(); ++i)
		projected_positions.insert(projected->getColumn(i)->getName(), i);
	const auto position = [&](const Member &member) {
		return member.type == ObjectType::Column ?
			projected_positions.value(member.original.name, projected->getColumnCount()) : projected->getColumnCount();
	};
	std::stable_sort(entry->members.begin(), entry->members.end(), [&](const Member &left, const Member &right) {
		return position(left) < position(right);
	});
	QStringList column_order;
	QHash<QString, QString> projected_to_draft;
	for(const auto &member : entry->members)
		if(member.type == ObjectType::Column && member.present && !member.original.name.isEmpty())
			projected_to_draft.insert(member.original.name, member.current.name);
	for(auto *object : *projected->getObjectList(ObjectType::Column))
	{
		const auto name = object->getName();
		if(Mdm::isAuditColumn(name))
			column_order.append(name);
		else if(projected_to_draft.contains(name))
			column_order.append(projected_to_draft.value(name));
	}
	for(const auto &member : entry->members)
		if(member.type == ObjectType::Column && member.present && member.original.name.isEmpty())
			column_order.append(member.current.name);
	if(Mdm::applyColumnOrder(live, column_order))
		actions.append(tr("Aligned column order for %1 with the projection.").arg(entry->name));

	if(deleted)
	{
		entry->deleted_definition = live->getSourceCode(SchemaParser::XmlCode);
		entry->deleted_dependencies = preserved_dependencies;
		for(auto type : {ObjectType::Index, ObjectType::Trigger})
			for(auto *object : *live->getObjectList(type))
				entry->deleted_dependencies << object->getSourceCode(SchemaParser::XmlCode);
	}
	entry->is_new = false;
	entry->draft = false;
	entry->original_name = projected->getSignature();
	entry->original_definition = projected->getSourceCode(SchemaParser::XmlCode);
	data->updateEntries();
}

void Mdm::ChangeRegister::acceptProjectedTable(Table *table)
{
	if(data->enabled)
		data->tables.append(data->start(table, false));
}

void Mdm::ChangeRegister::acceptProjectedDeclaration(BaseObject *object)
{
	if(!data->enabled)
		return;
	auto state = snapshot(object);
	state.name = object->getSignature();
	auto entry = std::find_if(data->standalone.begin(), data->standalone.end(), [&](const Member &member) {
		return member.object_id == object->getObjectId();
	});
	if(entry == data->standalone.end())
		data->standalone.append(Member{data->newId(), object->getObjectType(), object->getObjectId(), state, state, true});
	else
	{
		entry->original = state;
		entry->current = state;
	}
}

void Mdm::ChangeRegister::forgetProjectedDeclaration(BaseObject *object)
{
	data->standalone.removeIf([&](const Member &member) { return member.object_id == object->getObjectId(); });
}

bool Mdm::ChangeRegister::rebaseProjectedDeclaration(BaseObject *projected, const QSet<QString> &projected_names,
													 QStringList &actions)
{
	const auto type = projected->getObjectType();
	auto state = snapshot(projected);
	state.name = projected->getSignature();
	auto entry = std::find_if(data->standalone.begin(), data->standalone.end(), [&](const Member &member) {
		return member.type == type && member.original.name == state.name;
	});
	if(entry == data->standalone.end())
		entry = std::find_if(data->standalone.begin(), data->standalone.end(), [&](const Member &member) {
			return member.type == type && member.present && member.current.name == state.name &&
				   !projected_names.contains(member.original.name);
		});
	if(entry == data->standalone.end())
		return true;

	const auto before = entry->original;
	if(entry->present)
	{
		auto *live = data->model->getObject(entry->current.name, type);
		if(live && state.name == before.name && entry->current.name != before.name && projected_names.contains(entry->current.name))
		{
			if(data->model->getObject(before.name, type))
				throw Exception(tr("A declaration already occupies the original name %1.").arg(before.name),
								ErrorCode::AsgDuplicatedObject, PGM_FUNC, PGM_FILE, PGM_LINE);
			live->setName(projected->getName());
			live->setSchema(projected->getSchema());
			actions.append(tr("Canceled the rename of %1 because both declarations exist in the projection.").arg(before.name));
		}
		if(auto *domain = dynamic_cast<Domain *>(live); domain && !before.name.isEmpty())
		{
			auto *source = static_cast<Domain *>(projected);
			const auto baseline = domainDefinition(before.definition);
			const auto draft = domainDefinition(entry->current.definition);
			if(baseline.type == draft.type)
				domain->setType(source->getType());
			if(baseline.default_value == draft.default_value)
				domain->setDefaultValue(source->getDefaultValue());
			if(baseline.required == draft.required)
				domain->setNotNull(source->isNotNull());
			if(baseline.collation == draft.collation)
				domain->setCollation(source->getCollation());
			auto checks = source->getCheckConstraints();
			QSet<QString> edited;
			for(const auto &[name, value] : baseline.checks)
				if(!draft.checks.count(name) || draft.checks.at(name) != value)
					edited.insert(name);
			for(const auto &[name, value] : draft.checks)
				if(!baseline.checks.count(name))
					edited.insert(name);
			for(const auto &name : edited)
				if(draft.checks.count(name))
					checks[name] = draft.checks.at(name);
				else
					checks.erase(name);
			domain->removeCheckConstraints();
			for(const auto &[name, expression] : checks)
				domain->addCheckConstraint(name, expression);
			domain->updateDependencies();
			domain->setCodeInvalidated(true);
		}
		else if(live && !before.name.isEmpty() && before.definition == entry->current.definition)
		{
			if(auto *sequence = dynamic_cast<Sequence *>(live))
			{
				auto *source = static_cast<Sequence *>(projected);
				sequence->setValues(source->getMinValue(), source->getMaxValue(), source->getIncrement(),
									source->getStart(), source->getCache());
				sequence->setCycle(source->isCycle());
			}
			else if(auto *view = dynamic_cast<View *>(live))
			{
				auto *source = static_cast<View *>(projected);
				view->setSqlDefinition(source->getSqlDefinition());
				view->setWithNoData(source->isWithNoData());
				view->setTablespace(source->getTablespace());
			}
		}
		if(live)
		{
			entry->current = snapshot(live);
			entry->current.name = live->getSignature();
		}
	}
	entry->original = state;
	if(before.name != state.name || before.definition != state.definition)
		actions.append(tr("Updated the baseline for %1.").arg(state.name));
	return false;
}

bool Mdm::ChangeRegister::acceptProjectedDeclarationRemoval(ObjectType type, const QString &name, QStringList &actions)
{
	const auto entry = std::find_if(data->standalone.begin(), data->standalone.end(), [&](const Member &member) {
		return member.type == type && member.original.name == name;
	});
	if(entry == data->standalone.end())
		return false;
	if(entry->present && (entry->original.name != entry->current.name || entry->original.definition != entry->current.definition))
	{
		entry->original = {};
		actions.append(tr("Kept pending %1 as a new declaration.").arg(entry->current.name));
		return false;
	}
	if(!entry->present)
		data->standalone.erase(entry);
	return true;
}
