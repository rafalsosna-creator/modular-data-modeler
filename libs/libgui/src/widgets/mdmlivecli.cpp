/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#include "mdmlivecli.h"
#include "mainwindow.h"
#include "mdmchangeregister.h"
#include "mdmchangeregisterpanel.h"
#include "objectsscene.h"
#include "relationshipview.h"
#include "tableview.h"
#include "mdmcolumnform.h"
#include "mdmconstraintform.h"
#include "mdmexternalform.h"
#include "mdmsystemoperators.h"
#include "mdmmoduleform.h"
#include "mdmprojection.h"
#include "mdmrelationshipform.h"
#include "mdmstandardcolumns.h"
#include "mdmverification.h"
#include "modelwidget.h"
#include "dbobjects/constraintwidget.h"
#include "dbobjects/domainwidget.h"
#include "dbobjects/indexwidget.h"
#include "dbobjects/schemawidget.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDateTime>
#include <QDeadlineTimer>
#include <QElapsedTimer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QProcess>
#include <QThread>
#include <QScopedValueRollback>
#include <QScopeGuard>
#include <QPointer>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QSet>
#include <QTimer>
#include <QTemporaryDir>
#include <QUuid>
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace
{
constexpr int TimeoutMs = 3000;
constexpr int OpenTimeoutMs = 30000;
constexpr int ProjectionTimeoutMs = 120000;
constexpr qsizetype RequestLimit = 1024 * 1024;

QString sessionDirectory()
{
	const auto config = qEnvironmentVariable("PGMODELER_CONF_PATH");
	if(!config.isEmpty())
		return QDir(config).filePath("mdm-sessions");
	const auto base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
	return QDir(base).filePath("pgmodeler/mdm-sessions");
}

QString canonicalPath(const QString &path)
{
	if(path.isEmpty())
		return {};
	const QFileInfo file(path);
	if(const auto canonical = file.canonicalFilePath(); !canonical.isEmpty())
		return canonical;
	const auto parent = QFileInfo(file.absolutePath()).canonicalFilePath();
	return parent.isEmpty() ? file.absoluteFilePath() : QDir(parent).filePath(file.fileName());
}

bool samePath(const QString &left, const QString &right)
{
#ifdef Q_OS_WIN
	return left.compare(right, Qt::CaseInsensitive) == 0;
#else
	return left == right;
#endif
}

bool hasFileAt(const QString &path)
{
	const QFileInfo file(path);
	return file.exists() || file.isSymLink();
}

QJsonObject describeDiagram(ModelWidget &diagram)
{
	return {{"path", canonicalPath(diagram.getFilename())},
			{"sessionId", diagram.mdmEditSessionId()}, {"revision", diagram.mdmEditRevision()},
			{"dirty", diagram.isModified()}};
}

bool isTranslationAction(const QString &action)
{
	return action == "translation.create" || action == "translation.update" || action == "translation.remove";
}

QStringList translationColumns(const QString &value)
{
	if(value.trimmed().isEmpty())
		return {};
	auto names = value.split(',');
	for(auto &name : names)
		name = name.trimmed();
	return names;
}

bool isRegisterEdit(const QString &action)
{
	return action == "register.draft" || action == "register.move" || action == "register.revert" ||
		   action == "register.instruction.add" || action == "register.instruction.set" || action == "register.instruction.remove";
}

bool isModuleEdit(const QString &action)
{
	return action == "module.create" || action == "module.update" || action == "module.remove" || action == "module.move" ||
		   action == "module.standard-fields";
}

bool isRelationshipEdit(const QString &action)
{
	return action == "relationship.create" || action == "relationship.update" || action == "relationship.remove";
}

std::optional<Mdm::Kind> relationshipKind(const QString &kind)
{
	if(kind == "membership") return Mdm::Kind::Membership;
	if(kind == "ownership") return Mdm::Kind::Ownership;
	if(kind == "descriptive") return Mdm::Kind::Descriptive;
	if(kind == "reference") return Mdm::Kind::Reference;
	return {};
}

bool isProjectionEdit(const QString &action)
{
	return action == "projection.reset" || action == "projection.update";
}

bool isDeclarationEdit(const QString &action)
{
	return action == "schema.create" || action == "schema.update" || action == "schema.remove" ||
		   action == "domain.create" || action == "domain.update" || action == "domain.remove";
}

bool isIndexEdit(const QString &action)
{
	return action == "index.create" || action == "index.update" || action == "index.remove";
}

bool isConstraintEdit(const QString &action)
{
	return action == "constraint.create" || action == "constraint.update" || action == "constraint.remove";
}

bool isExternalEdit(const QString &action)
{
	return action == "external.create" || action == "external.import" ||
		   action == "external.update" || action == "external.remove";
}

bool isHistoryAction(const QString &action)
{
	return action == "diagram.undo" || action == "diagram.redo";
}

bool isLayoutAction(const QString &action)
{
	return action == "layout.place" || action == "layout.resize" || action == "layout.fold" ||
		   action == "layout.route" || action == "layout.reset-route";
}

QString readGeometryPair(QJsonObject &request, bool resize, bool required)
{
	const auto *first = resize ? "width" : "x";
	const auto *second = resize ? "height" : "y";
	if(!required && !request.contains(first) && !request.contains(second))
		return {};
	if(!request.contains(first) || !request.contains(second))
		return resize ? QStringLiteral("Supply both width and height.") : QStringLiteral("Supply both x and y.");
	for(const auto *flag : {first, second})
	{
		bool valid = false;
		const auto value = request.value(flag).toString().toDouble(&valid);
		if(!valid || !std::isfinite(value) || (resize && value < 1))
			return QStringLiteral("Supply finite coordinates or sizes of at least one unit.");
		request.insert(flag, value);
	}
	return {};
}

bool isReadAction(const QString &action)
{
	return action == "diagram.list" || action == "diagram.inspect" || action == "diagram.verify" || action == "register.list";
}

QJsonObject response(const QJsonObject &request, int exit_code, const QString &code, const QString &message = {},
					 ModelWidget *diagram = nullptr)
{
	const QString action = request.value("action").toString();
	const auto mode = request.value("preview").toBool() ? "preview" : (isReadAction(action) ? "read" : "apply");
	QJsonArray diagnostics;
	if(!message.isEmpty())
		diagnostics.append(QJsonObject{{"severity", "error"}, {"code", code}, {"message", message}});
	return {{"schemaVersion", 1}, {"action", action.isEmpty() ? QJsonValue() : QJsonValue(action)},
			{"mode", action.isEmpty() ? QJsonValue() : QJsonValue(mode)}, {"ok", exit_code == 0}, {"code", code},
			{"diagram", diagram ? QJsonValue(describeDiagram(*diagram)) : QJsonValue()},
			{"changes", QJsonArray()}, {"diagnostics", diagnostics}, {"data", QJsonObject()},
			{"exitCode", exit_code}};
}

QByteArray frame(const QJsonObject &object)
{
	return QJsonDocument(object).toJson(QJsonDocument::Compact) + '\n';
}

QJsonObject describeColumn(Column &column)
{
	return {{"type", *column.getType()}, {"mandatory", column.isNotNull()},
			{"description", column.getDiagramDescription()}, {"default", column.getDefaultValue()}};
}

using VerificationDefinitions = QMap<QString, QJsonObject>;

VerificationDefinitions verificationDefinitions(DatabaseModel &model, const QString &translation_table = {},
												bool full_model = false)
{
	VerificationDefinitions result;
	const auto add = [&](BaseObject &object, const QString &kind, const QString &table, int position = -1) {
		const auto name = table.isEmpty() ? object.getSignature() : object.getName();
		auto entry = QJsonObject{{"kind", kind}, {"name", name}, {"table", table},
								 {"definition", object.getSourceCode(SchemaParser::XmlCode)}};
		if(position >= 0)
			entry.insert("position", position);
		if(full_model && !object.getDiagramDescription().isEmpty())
			entry.insert("description", object.getDiagramDescription());
		if(auto *graphic = dynamic_cast<BaseGraphicObject *>(&object); full_model && graphic)
			if(const auto &external = graphic->getDiagramLayout().external_table)
				entry.insert("external", QJsonObject{{"sourceDbm", external->source_file}, {"sourceTable", external->source_table}});
		if(auto *column = dynamic_cast<Column *>(&object))
			entry.insert("column", describeColumn(*column));
		result.insert(kind + QChar(0x1f) + table + QChar(0x1f) + name, entry);
	};
	for(auto *object : *model.getObjectList(ObjectType::Table))
	{
		auto *table = static_cast<Table *>(object);
		const auto name = table->getSignature();
		if(full_model)
			add(*table, "table", {});
		for(unsigned i = 0; i < table->getColumnCount(); ++i)
			add(*table->getColumn(i), "column", name, static_cast<int>(i));
		for(auto *constraint : *table->getObjectList(ObjectType::Constraint))
			add(*constraint, "constraint", name);
		for(auto *index : *table->getObjectList(ObjectType::Index))
			add(*index, "index", name);
	}
	for(auto *extension : *model.getObjectList(ObjectType::Extension))
		add(*extension, "extension", {});
	for(auto *relationship : *model.getObjectList(ObjectType::BaseRelationship))
		add(*relationship, "relationship", {});
	if(!translation_table.isEmpty() || full_model)
	{
		if(auto *table = model.getTable(translation_table))
			add(*table, "table", {});
		for(auto *sequence : *model.getObjectList(ObjectType::Sequence))
			add(*sequence, "sequence", {});
		for(auto *permission : *model.getObjectList(ObjectType::Permission))
			add(*permission, "permission", {});
	}
	if(full_model)
	{
		for(auto *schema : *model.getObjectList(ObjectType::Schema))
			add(*schema, "schema", {});
		for(auto *domain : *model.getObjectList(ObjectType::Domain))
			add(*domain, "domain", {});
		for(auto *relationship : *model.getObjectList(ObjectType::Relationship))
			add(*relationship, "relationship", {});
	}
	return result;
}

QJsonObject describeRegisterEntry(const Mdm::MigrationEntry &entry)
{
	QJsonObject result{{"id", entry.id}, {"kind", entry.kind}, {"table", entry.table},
					   {"object", entry.object}, {"before", entry.before}, {"after", entry.after},
					   {"instruction", entry.instruction}, {"active", entry.active}};
	if(entry.column_draft)
		result.insert("columnDraft", *entry.column_draft);
	return result;
}

VerificationDefinitions registerDefinitions(const Mdm::ChangeRegister &reg)
{
	VerificationDefinitions result;
	int position = 0;
	for(const auto &entry : reg.entries(true))
	{
		auto description = describeRegisterEntry(entry);
		description.insert("position", position++);
		description.insert("tableStatus", static_cast<int>(entry.table_status));
		result.insert("register:" + entry.id, QJsonObject{{"kind", "register-entry"}, {"name", entry.id}, {"entry", description}});
	}
	return result;
}

VerificationDefinitions editDefinitions(DatabaseModel &model, const QString &translation_table = {}, bool full_model = false)
{
	auto &change_register = model.getChangeRegister();
	change_register.refresh();
	auto definitions = verificationDefinitions(model, translation_table, full_model);
	definitions.insert(registerDefinitions(change_register));
	return definitions;
}

QJsonArray verificationChanges(const VerificationDefinitions &before, const VerificationDefinitions &after)
{
	auto keys = before.keys();
	keys.append(after.keys());
	keys.removeDuplicates();
	keys.sort();
	QJsonArray changes;
	for(const auto &key : keys)
	{
		const auto original = before.value(key);
		const auto updated = after.value(key);
		if(original == updated)
			continue;

		const auto &identified = updated.isEmpty() ? original : updated;
		auto change = QJsonObject{{"operation", original.isEmpty() ? "create" : updated.isEmpty() ? "remove" : "update"},
			{"kind", identified.value("kind")}, {"name", identified.value("name")},
			{"before", original.isEmpty() ? QJsonValue() : QJsonValue(original)},
			{"after", updated.isEmpty() ? QJsonValue() : QJsonValue(updated)}};
		if(!identified.value("table").toString().isEmpty())
			change.insert("table", identified.value("table"));
		changes.append(change);
	}
	return changes;
}

QJsonObject verifyDiagram(const QJsonObject &request, ModelWidget &diagram, const QString &table_name)
{
	try
	{
		const bool repair = request.value("action").toString() == "diagram.repair";
		const bool apply = repair && !request.value("preview").toBool();
		auto *model = diagram.getDatabaseModel();
		std::unique_ptr<DatabaseModel> snapshot;
		if(!apply)
			snapshot = model->verificationSnapshot(diagram.getFilename(), true);
		if(snapshot)
			model = snapshot.get();
		auto *table = table_name.isEmpty() ? nullptr : model->getTable(table_name);
		if(!table_name.isEmpty() && !table)
			return response(request, 4, "object_not_found", "The selected table was not found.", &diagram);

		const auto before = editDefinitions(*model);
		const auto verification = apply ? diagram.repairMdm(table) : Mdm::verify(model, table);
		const bool clean = verification.problems.isEmpty() && verification.repairs.isEmpty();
		const bool ok = repair || clean;
		auto result = response(request, ok ? 0 : 7, ok ? "ok" : "verification_issues", {}, &diagram);
		result.insert("changes", verificationChanges(before, editDefinitions(*model)));
		QJsonArray diagnostics;
		for(const auto &message : verification.problems)
			diagnostics.append(QJsonObject{{"severity", "error"}, {"code", "mdm_problem"}, {"message", message}});
		for(const auto &message : verification.repairs)
			diagnostics.append(QJsonObject{{"severity", apply ? "info" : "warning"},
										   {"code", apply ? "mdm_repair_applied" : "mdm_repair_available"}, {"message", message}});
		result.insert("diagnostics", diagnostics);
		return result;
	}
	catch(Exception &error)
	{
		const auto code = request.value("action").toString() == "diagram.repair" ? "validation_rejected" : "verification_issues";
		return response(request, 7, code, error.getErrorMessage(), &diagram);
	}
	catch(const std::exception &error)
	{
		return response(request, 7, "validation_rejected", QString::fromUtf8(error.what()), &diagram);
	}
}

QJsonObject editRegister(const QJsonObject &request, ModelWidget &diagram)
{
	auto *model = diagram.getDatabaseModel();
	const auto action = request.value("action").toString();
	const bool preview = request.value("preview").toBool();
	if(!model->getChangeRegister().isEnabled() || model->isProtected())
		return response(request, 7, "validation_rejected", "The change register is unavailable or protected.", &diagram);
	if(!preview && diagram.getOperationList()->isOperationChainStarted())
		return response(request, 3, "modeler_unavailable", "Modeler is editing the diagram.", &diagram);

	try
	{
		auto snapshot = preview ? model->verificationSnapshot(diagram.getFilename(), true) : nullptr;
		auto *target = snapshot ? snapshot.get() : model;
		auto &reg = target->getChangeRegister();
		const auto id = request.value("entry").toString();
		const auto text = request.value("text").toString();
		const auto entries = reg.entries(true);
		const auto entry = std::find_if(entries.cbegin(), entries.cend(), [&](const auto &item) { return item.id == id; });
		const auto before = registerDefinitions(reg);
		QJsonArray model_changes;
		QString added_id;
		if(action == "register.instruction.add")
			added_id = reg.addInstruction(text);
		else if(action == "register.draft")
		{
			auto *table = target->getTable(request.value("table").toString());
			if(!table)
				return response(request, 4, "object_not_found", "The selected table was not found.", &diagram);
			const auto draft = request.value("draft").toBool();
			QString error;
			if(request.contains("column"))
			{
				auto *column = table->getColumn(request.value("column").toString());
				if(!column)
					return response(request, 4, "object_not_found", "The selected column was not found.", &diagram);
				const auto drafts = reg.columnDrafts(table);
				const auto current = drafts.constFind(column->getObjectId());
				if(current == drafts.cend() || current.value() != draft)
					error = reg.toggleColumnDraft(column);
			}
			else
			{
				const auto status = reg.tableStatus(table);
				if(status == Mdm::MigrationTableStatus::Existing || (status == Mdm::MigrationTableStatus::Draft) != draft)
					error = reg.toggleTableDraft(table);
			}
			if(!error.isEmpty())
				return response(request, 7, "validation_rejected", error, &diagram);
		}
		else if(entry == entries.cend())
			return response(request, 4, "object_not_found", "The change-register entry was not found.", &diagram);
		else if(action == "register.instruction.set")
			reg.setInstruction(id, text);
		else if(action == "register.instruction.remove")
			reg.clearInstruction(id);
		else if(action == "register.move")
		{
			const bool before_reference = request.contains("before");
			const auto reference = request.value(before_reference ? "before" : "after").toString();
			const auto reference_entry = std::find_if(entries.cbegin(), entries.cend(), [&](const auto &item) {
				return item.id == reference;
			});
			if(reference_entry == entries.cend())
				return response(request, 4, "object_not_found", "The reference change-register entry was not found.", &diagram);
			const auto current = entry - entries.cbegin();
			auto destination = reference_entry - entries.cbegin();
			if(destination != current)
			{
				destination += before_reference ? 0 : 1;
				if(current < destination)
					--destination;
				reg.move(id, entries.at(destination).id);
			}
		}
		else
		{
			const auto original_model = verificationDefinitions(*target, {}, true);
			bool changed;
			if(snapshot)
			{
				OperationList operations(target);
				changed = Mdm::revertRegisterChange(target, &operations, id);
			}
			else
				changed = Mdm::revertRegisterChange(target, diagram.getOperationList(), id);
			if(!changed)
				return response(request, 7, "validation_rejected", "This change-register entry cannot be reverted.", &diagram);
			model_changes = verificationChanges(original_model, verificationDefinitions(*target, {}, true));
		}

		const auto after = registerDefinitions(reg);
		if(!preview && (before != after || !model_changes.isEmpty()))
		{
			if(action == "register.revert")
				for(auto *scene : diagram.getScenes())
					scene->refreshModuleMemberships();
			diagram.markMdmCliEdit();
			if(action == "register.revert")
				emit diagram.s_objectModified();
		}
		for(const auto &change : verificationChanges(before, after))
			model_changes.append(change);
		auto result = response(request, 0, "ok", {}, &diagram);
		result.insert("changes", model_changes);
		if(!added_id.isEmpty())
			result.insert("data", QJsonObject{{"entry", added_id}});
		return result;
	}
	catch(Exception &error)
	{
		return response(request, 7, "validation_rejected", error.getErrorMessage(), &diagram);
	}
}

struct MissingMdmObject : std::runtime_error
{
	using std::runtime_error::runtime_error;
};

bool applyRelationshipEdit(const QJsonObject &request, DatabaseModel *model, OperationList *operations)
{
	using Mdm::Kind;
	const auto action = request.value("action").toString();
	const auto requested_kind = relationshipKind(request.value("kind").toString());
	const auto table = [&](const char *key) {
		auto *result = model->getTable(request.value(key).toString());
		if(!result)
			throw MissingMdmObject("The selected relationship module was not found.");
		return result;
	};
	std::optional<Mdm::MembershipEnds> membership;
	std::optional<Mdm::Link> link;
	BaseRelationship *relationship = nullptr;
	Table *owner = nullptr;
	Table *from = nullptr;
	Table *to = nullptr;
	if(action != "relationship.create")
	{
		if(request.contains("parent"))
		{
			auto *parent = table("parent");
			auto *child = table("child");
			if(!Mdm::isModuleMembership(model, parent, child))
				throw MissingMdmObject("The selected module membership was not found.");
			membership = Mdm::MembershipEnds{parent, child};
		}
		else
		{
			owner = table("fk-table");
			auto *key = owner->getConstraint(request.value("fk-constraint").toString());
			if(key && key->getConstraintType() == ConstraintType::ForeignKey)
				relationship = model->getRelationship(owner, key->getReferencedTable(), key);
			link = Mdm::describeLink(relationship);
			if(!link)
				throw MissingMdmObject("The selected MDM foreign key relationship was not found.");
		}
	}
	if(action == "relationship.remove")
	{
		if(!membership)
			return Mdm::removeModuleRelationship(model, operations, relationship);
		const auto error = Mdm::disconnectModuleMembership(model, operations, membership->parent, membership->child);
		if(!error.isEmpty())
			throw std::runtime_error(error.toUtf8().constData());
		return true;
	}

	const auto kind = requested_kind.value_or(link ? link->kind : Kind::Membership);
	const bool converting = link && kind != link->kind;
	const bool setting_fields = request.contains("from") || request.contains("to") || request.contains("role") ||
								request.contains("mandatory") || request.contains("outside-path");
	if(converting && !setting_fields)
	{
		if(!Mdm::changeModuleRelationshipKind(model, operations, relationship, kind))
			throw std::runtime_error("This relationship type conversion is unavailable.");
		return true;
	}
	if(converting && (kind == Kind::Membership || kind == Kind::Descriptive || link->kind == Kind::Descriptive))
		throw std::runtime_error("This relationship type and field change cannot be applied together.");
	if(membership)
	{
		if(kind == Kind::Descriptive)
			throw std::runtime_error("A membership can be changed to Ownership or Reference.");
		from = kind == Kind::Reference ? membership->child : membership->parent;
		to = kind == Kind::Reference ? membership->parent : membership->child;
	}
	else if(link)
	{
		from = kind == Kind::Ownership ? link->graphical_target : owner;
		to = kind == Kind::Ownership ? owner : link->graphical_target;
	}
	if(request.contains("from"))
		from = table("from");
	if(request.contains("to"))
		to = table("to");
	if(!from || !to)
		throw MissingMdmObject("The relationship endpoints were not found.");

	const auto role = request.value("role").toString(link ? link->role : QString());
	const auto mandatory = request.value("mandatory").toBool(link ? link->mandatory :
														kind == Kind::Ownership || kind == Kind::Descriptive);
	bool outside_path = false;
	if(kind == Kind::Ownership)
	{
		const auto child = Mdm::describe(to);
		const auto parent = Mdm::describe(from);
		const bool outside_default = converting ? (!child || !parent || child->path != parent->fullMnemonic()) :
													 (link && !link->in_path);
		outside_path = request.value("outside-path").toBool(outside_default);
	}
	return Mdm::applyModuleConnection(model, operations, kind, from, to, role, mandatory, outside_path,
									  relationship, kind == Kind::Reference ? std::nullopt : membership);
}

QString identifierName(QString value)
{
	value = value.trimmed();
	if(value.startsWith('"') && value.endsWith('"'))
		value = value.mid(1, value.size() - 2).replace(QString(2, QChar(34)), QString(QChar(34)));
	return value;
}

QRegularExpressionMatch qualifiedDomain(const QString &name)
{
	static const QRegularExpression pattern(QStringLiteral(R"sql(^("(?:[^"]|"")*"|[^".]+)\.("(?:[^"]|"")*"|[^".]+)$)sql"));
	return pattern.match(name);
}

void applyDeclarationEdit(const QJsonObject &request, DatabaseModel *model, OperationList *operations)
{
	const auto action = request.value("action").toString();
	const bool schema_edit = action.startsWith("schema.");
	const bool creating = action.endsWith(".create");
	const bool removing = action.endsWith(".remove");
	const auto name = request.value(schema_edit ? "schema" : "domain").toString();
	const auto domain_name = qualifiedDomain(name);
	const auto schema_name = identifierName(schema_edit ? name : domain_name.captured(1));
	auto *schema = model->getSchema(BaseObject::formatName(schema_name));
	if(!schema && (!schema_edit || !creating))
		throw MissingMdmObject("The selected schema was not found.");
	auto *domain = schema_edit ? nullptr : model->getDomain(schema->getName(true) + '.' +
												 BaseObject::formatName(identifierName(domain_name.captured(2))));
	BaseObject *existing = schema_edit ? static_cast<BaseObject *>(schema) : domain;
	if(creating && existing)
		throw std::runtime_error("An object of this kind already uses the selected name.");
	if(!creating && !existing)
		throw MissingMdmObject("The selected declaration was not found.");
	if(model->isProtected() || (schema && schema->isProtected()) ||
	   (existing && (existing->isProtected() || existing->isSystemObject())))
		throw std::runtime_error("The selected declaration is protected.");

	if(removing)
	{
		operations->registerObject(existing, Operation::ObjRemoved);
		try
		{
			model->removeObject(existing);
		}
		catch(...)
		{
			operations->removeLastOperation();
			throw;
		}
		return;
	}

	const auto requested_name = identifierName(request.value("new-name").toString(schema_edit ?
															schema_name : identifierName(domain_name.captured(2))));
	if(schema_edit)
	{
		SchemaWidget editor;
		editor.setAttributes(model, operations, schema);
		editor.name_edt->setText(requested_name);
		if(request.contains("description"))
			editor.comment_edt->setPlainText(request.value("description").toString());
		editor.applyConfiguration();
		return;
	}

	DomainWidget editor;
	editor.setAttributes(model, operations, schema, domain);
	editor.name_edt->setText(requested_name);
	const auto type = request.contains("type") ? PgSqlType::parseString(request.value("type").toString()) : domain->getType();
	const auto required = request.value("mandatory").toBool(domain && domain->isNotNull());
	const auto default_value = request.value("clear-default").toBool() ? QString() :
							 request.value("default").toString(domain ? domain->getDefaultValue() : QString());
	auto checks = domain ? domain->getCheckConstraints() : attribs_map{};
	const auto spec = request.value("spec-json").toObject();
	if(spec.contains("checks"))
	{
		checks.clear();
		const auto specified_checks = spec.value("checks").toObject();
		for(auto it = specified_checks.constBegin(); it != specified_checks.constEnd(); ++it)
			checks[it.key()] = it.value().toString();
	}
	editor.setDefinition(type, required, default_value, checks);
	editor.applyConfiguration();
}

QString validateIndexSpec(const QJsonObject &spec)
{
	for(auto it = spec.constBegin(); it != spec.constEnd(); ++it)
	{
		const auto &key = it.key();
		const auto &value = it.value();
		const bool valid = (key == "keys" && value.isArray()) ||
						   (key == "include" && (value.isArray() || value.isNull())) ||
						   (key == "unique" && value.isBool()) ||
						   (key == "method" && value.isString()) ||
						   (key == "where" && (value.isString() || value.isNull()));
		if(!valid)
			return QStringLiteral("Invalid index specification property: %1.").arg(key);
	}
	for(const auto &value : spec.value("keys").toArray())
	{
		const auto key = value.toObject();
		if(key.contains("column") == key.contains("expression"))
			return QStringLiteral("Each index key requires exactly one column or expression.");
		for(auto it = key.constBegin(); it != key.constEnd(); ++it)
		{
			const auto &name = it.key();
			const auto &property = it.value();
			if(name != "column" && name != "expression" && name != "order" && name != "nulls" &&
			   name != "operatorClass" && name != "collation")
				return QStringLiteral("Unknown index key property: %1.").arg(name);
			if(property.isNull() && name != "column" && name != "expression")
				continue;
			if(!property.isString() || property.toString().trimmed().isEmpty())
				return QStringLiteral("Index key property %1 requires a value.").arg(name);
		}
		const auto order = key.value("order").toString().toLower();
		const auto nulls = key.value("nulls").toString().toLower();
		if((!order.isEmpty() && order != "asc" && order != "desc") ||
		   (!nulls.isEmpty() && nulls != "first" && nulls != "last"))
			return QStringLiteral("Use ASC or DESC for order and FIRST or LAST for nulls.");
	}
	for(const auto &value : spec.value("include").toArray())
		if(!value.isString() || value.toString().trimmed().isEmpty())
			return QStringLiteral("Specify included columns by name.");
	if(spec.contains("method") && !IndexingType::getTypes().contains(spec.value("method").toString().toLower()))
		return QStringLiteral("The index method is not supported by Modeler.");
	return {};
}

void applyIndexEdit(const QJsonObject &request, DatabaseModel *model, OperationList *operations, Table *table)
{
	const auto action = request.value("action").toString();
	const auto name = identifierName(request.value("index").toString());
	const auto new_name = identifierName(request.value("new-name").toString(name));
	auto *index = table->getIndex(name);
	if(action == "index.create" && index)
		throw std::runtime_error("An index with the selected name already exists.");
	if(action != "index.create" && !index)
		throw MissingMdmObject("The selected index was not found.");
	if(!name.endsWith("_i") || !new_name.endsWith("_i"))
		throw std::runtime_error("Select an independent index with an _i suffix.");
	if(model->isProtected() || table->isProtected() ||
	   (index && (index->isProtected() || index->isAddedByRelationship())))
		throw std::runtime_error("The selected object is protected.");
	if(index && action == "index.remove")
	{
		operations->registerObject(index, Operation::ObjRemoved, table->getObjectIndex(index), table);
		try
		{
			table->removeObject(index);
		}
		catch(...)
		{
			operations->removeLastOperation();
			throw;
		}
		table->setModified(true);
		return;
	}

	const auto spec = request.value("spec-json").toObject();
	const auto method = spec.contains("method") ? IndexingType(spec.value("method").toString().toLower()) :
												  (index ? index->getIndexingType() : IndexingType(IndexingType::Btree));
	const auto predicate = spec.value("where").toString(spec.contains("where") || !index ? QString() : index->getPredicate());
	const auto unique = spec.value("unique").toBool(index && index->getIndexAttribute(Index::Unique));
	const auto resolveColumn = [table](const QString &identifier) {
		auto *column = table->getColumn(identifierName(identifier));
		if(!column)
			throw MissingMdmObject("An index column was not found on the selected table.");
		return column;
	};
	std::vector<Column *> include;
	if(spec.contains("include"))
	{
		for(const auto &value : spec.value("include").toArray())
		{
			auto *column = resolveColumn(value.toString());
			if(std::find(include.cbegin(), include.cend(), column) != include.cend())
				throw std::runtime_error("An included index column was repeated.");
			include.push_back(column);
		}
	}
	else if(index)
		include = index->getColumns();

	std::vector<IndexElement> keys;
	if(spec.contains("keys"))
	{
		for(const auto &value : spec.value("keys").toArray())
		{
			const auto definition = value.toObject();
			IndexElement key;
			if(definition.contains("column"))
				key.setColumn(resolveColumn(definition.value("column").toString()));
			else
				key.setExpression(definition.value("expression").toString());
			const auto order = definition.value("order").toString().toLower();
			const auto nulls = definition.value("nulls").toString().toLower();
			key.setSortingEnabled(!order.isEmpty() || !nulls.isEmpty());
			key.setSortingAttribute(Element::AscOrder, order != "desc");
			key.setSortingAttribute(Element::NullsFirst, nulls.isEmpty() ? order == "desc" : nulls == "first");
			if(const auto op_class = definition.value("operatorClass").toString(); !op_class.isEmpty())
			{
				auto *object = model->getOperatorClass(op_class);
				if(!object)
					throw MissingMdmObject("The index operator class was not found in the model.");
				key.setOperatorClass(object);
			}
			if(const auto collation = definition.value("collation").toString(); !collation.isEmpty())
			{
				auto *object = model->getCollation(collation);
				if(!object)
					throw MissingMdmObject("The index collation was not found in the model.");
				key.setCollation(object);
			}
			keys.push_back(key);
		}
	}
	else if(index)
		keys = index->getIndexElements();
	if(keys.empty())
		throw std::runtime_error("Specify at least one index key.");

	IndexWidget editor;
	editor.setAttributes(model, operations, table, index);
	editor.name_edt->setText(new_name);
	editor.setDefinition(method, keys, include, predicate, unique);
	editor.applyConfiguration();
}

QString validateExclusionSpec(const QJsonObject &spec)
{
	for(auto it = spec.constBegin(); it != spec.constEnd(); ++it)
	{
		const auto &key = it.key();
		const auto &value = it.value();
		const bool valid = (key == "method" && (value.isNull() ||
							(value.isString() && IndexingType::getTypes().contains(value.toString().toLower())))) ||
						   (key == "elements" && value.isArray() && !value.toArray().isEmpty()) ||
						   (key == "where" && (value.isNull() || value.isString()));
		if(!valid)
			return QStringLiteral("Invalid exclusion specification property: %1.").arg(key);
	}
	for(const auto &value : spec.value("elements").toArray())
	{
		const auto element = value.toObject();
		if(element.size() != 2 || element.contains("column") == element.contains("expression") ||
		   element.value("operator").toString().trimmed().isEmpty() ||
		   element.value(element.contains("column") ? "column" : "expression").toString().trimmed().isEmpty())
			return QStringLiteral("An exclusion element requires exactly one column or expression and an operator.");
	}
	return {};
}

std::vector<Column *> constraintColumns(Table *table, const QString &raw)
{
	std::vector<Column *> columns;
	if(raw.trimmed().isEmpty())
		return columns;
	for(const auto &name : raw.split(','))
	{
		auto *column = table->getColumn(identifierName(name.trimmed()));
		if(!column)
			throw MissingMdmObject("A selected constraint column was not found on the table.");
		if(std::find(columns.cbegin(), columns.cend(), column) != columns.cend())
			throw std::runtime_error("A selected constraint column was repeated.");
		columns.push_back(column);
	}
	return columns;
}

void applyConstraintEdit(const QJsonObject &request, DatabaseModel *model, OperationList *operations, Table *table)
{
	const auto action = request.value("action").toString();
	const auto name = identifierName(request.value("constraint").toString());
	const auto new_name = identifierName(request.value("new-name").toString(name));
	auto *constraint = table->getConstraint(name);
	if(action == "constraint.create" && constraint)
		throw std::runtime_error("A constraint with the selected name already exists.");
	if(action != "constraint.create" && !constraint)
		throw MissingMdmObject("The selected constraint was not found.");
	if(model->isProtected() || table->isProtected() || table->getSchema()->isProtected() ||
	   (constraint && (!Mdm::isDiagramConstraint(constraint) || constraint->isProtected() ||
					   constraint->isAddedByRelationship())))
		throw std::runtime_error("The selected constraint cannot be edited.");
	if(constraint && action == "constraint.remove")
	{
		operations->registerObject(constraint, Operation::ObjRemoved, table->getObjectIndex(constraint), table);
		try
		{
			table->removeObject(constraint);
		}
		catch(...)
		{
			operations->removeLastOperation();
			throw;
		}
		table->setModified(true);
		static_cast<Schema *>(table->getSchema())->setModified(true);
		return;
	}

	const auto kind = request.value("kind").toString();
	auto type = constraint ? constraint->getConstraintType() :
					  ConstraintType(kind == "unique" ? ConstraintType::Unique :
									 kind == "check" ? ConstraintType::Check : ConstraintType::Exclude);
	const auto requireOnly = [&request](const QStringList &compatible) {
		for(const auto &flag : {"preset", "columns", "expression", "nulls-not-distinct", "minimum", "maximum",
								"lower-column", "upper-column", "partition-columns", "spec-json"})
			if(request.contains(flag) && !compatible.contains(flag))
				throw std::runtime_error("A parameter does not apply to the selected constraint type.");
	};
	auto expression = constraint ? constraint->getExpression() : QString();
	auto columns = constraint ? constraint->getColumns(Constraint::SourceCols) : std::vector<Column *>{};
	auto elements = constraint ? constraint->getExcludeElements() : std::vector<ExcludeElement>{};
	auto method = constraint ? constraint->getIndexType() : IndexingType(IndexingType::Null);
	bool nulls_not_distinct = constraint && constraint->isNullsNotDistinct();
	std::unique_ptr<Extension> gist;
	if(type == ConstraintType::Unique)
	{
		requireOnly({"columns", "nulls-not-distinct"});
		if(request.contains("columns"))
			columns = constraintColumns(table, request.value("columns").toString());
		if(columns.empty())
			throw std::runtime_error("Specify the columns of the unique constraint.");
		nulls_not_distinct = request.value("nulls-not-distinct").toBool(nulls_not_distinct);
	}
	else if(type == ConstraintType::Check)
	{
		requireOnly({"expression", "preset", "columns", "minimum", "maximum"});
		if(request.contains("preset"))
		{
			if(request.contains("expression"))
				throw std::runtime_error("Use a check preset or an explicit expression.");
			const auto selection = constraintColumns(table, request.value("columns").toString());
			const auto presets = Mdm::standardCheckPresets(selection);
			const auto label = request.value("preset").toString();
			const auto preset = std::find_if(presets.cbegin(), presets.cend(), [&label](auto option) {
				return Mdm::fieldCheckLabel(option).compare(label, Qt::CaseInsensitive) == 0;
			});
			if(preset == presets.cend())
				throw std::runtime_error("The requested check preset does not apply to the selected columns.");
			const auto minimum = request.value("minimum").toString();
			const auto maximum = request.value("maximum").toString();
			if(*preset == Mdm::ConstraintPreset::NumericRange)
			{
				static const QRegularExpression decimal(R"(^[+-]?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)$)");
				if(!decimal.match(minimum).hasMatch() || !decimal.match(maximum).hasMatch() ||
				   minimum.toDouble() > maximum.toDouble())
					throw std::runtime_error("Supply valid minimum and maximum values for the numeric range.");
			}
			else if(request.contains("minimum") || request.contains("maximum"))
				throw std::runtime_error("Only the numericRange preset accepts minimum and maximum values.");
			expression = Mdm::checkPresetExpression(*preset, selection, minimum, maximum);
		}
		else
		{
			if(request.contains("columns") || request.contains("minimum") || request.contains("maximum"))
				throw std::runtime_error("Pass preset arguments with a check preset.");
			expression = request.value("expression").toString(expression);
		}
		if(expression.trimmed().isEmpty())
			throw std::runtime_error("Specify a check expression or preset.");
	}
	else
	{
		requireOnly({"preset", "lower-column", "upper-column", "partition-columns", "spec-json"});
		if(request.contains("preset"))
		{
			if(request.value("preset") != "no-overlap" || request.contains("spec-json"))
				throw std::runtime_error("Use the no-overlap preset or an exclusion specification.");
			auto *lower = table->getColumn(identifierName(request.value("lower-column").toString()));
			auto *upper = table->getColumn(identifierName(request.value("upper-column").toString()));
			if(!lower || !upper)
				throw MissingMdmObject("The lower and upper columns were not found on the table.");
			const auto range = Mdm::constraintRangeConstructor(lower->getType());
			if(lower == upper || range.isEmpty() || range != Mdm::constraintRangeConstructor(upper->getType()) ||
			   !lower->getType().isEquivalentTo(upper->getType()))
				throw std::runtime_error("Select two distinct, compatible range bounds.");
			const auto keys = constraintColumns(table, request.value("partition-columns").toString());
			if(std::find(keys.cbegin(), keys.cend(), lower) != keys.cend() ||
			   std::find(keys.cbegin(), keys.cend(), upper) != keys.cend())
				throw std::runtime_error("Range bounds cannot also be partition columns.");
			auto draft = Mdm::noOverlapDraft(model, new_name, keys, lower, upper);
			if(std::any_of(draft.elements.begin(), draft.elements.end(), [](auto &element) { return !element.getOperator(); }))
				throw std::runtime_error("The model lacks an operator required for the selected range or partition columns.");
			if(!constraint)
			{
				Mdm::addConstraint(model, operations, table, type, draft);
				return;
			}
			elements = std::move(draft.elements);
			method = IndexingType::Gist;
			expression.clear();
			if(draft.needs_btree_gist)
				gist = Mdm::newNoOverlapExtension(model, table);
		}
		else
		{
			if(request.contains("lower-column") || request.contains("upper-column") || request.contains("partition-columns"))
				throw std::runtime_error("Supply range and partition columns with the no-overlap preset.");
			const auto spec = request.value("spec-json").toObject();
			if(spec.contains("method"))
			{
				const auto selected = spec.value("method");
				method = selected.isNull() ? IndexingType(IndexingType::Null) : IndexingType(selected.toString().toLower());
			}
			if(spec.contains("where"))
				expression = spec.value("where").toString();
			if(spec.contains("elements"))
			{
				elements.clear();
				for(const auto &value : spec.value("elements").toArray())
				{
					const auto definition = value.toObject();
					const auto operator_name = definition.value("operator").toString();
					auto *op = model->getOperator(operator_name);
					ExcludeElement element;
					if(definition.contains("column"))
					{
						auto *column = table->getColumn(identifierName(definition.value("column").toString()));
						if(!column)
							throw MissingMdmObject("An exclusion column was not found on the table.");
						element.setColumn(column);
						if(!op)
							op = Mdm::systemOperator(model, operator_name, column->getType(), column->getType());
					}
					else
						element.setExpression(definition.value("expression").toString());
					if(!op)
						throw MissingMdmObject("The exclusion operator was not found. Use its Modeler signature.");
					element.setOperator(op);
					elements.push_back(element);
				}
			}
			if(elements.empty())
				throw std::runtime_error("Specify the elements of the exclusion constraint.");
		}
	}

	ConstraintWidget editor;
	editor.setAttributes(model, operations, table, constraint);
	editor.setDefinition(type, new_name, expression, columns, elements, method, nulls_not_distinct);
	if(!gist)
	{
		editor.applyDefinition();
		return;
	}

	model->addExtension(gist.get());
	operations->startOperationChain(true);
	const auto finish = qScopeGuard([&] { operations->finishOperationChain(); });
	auto *extension = gist.release();
	bool registered = false;
	try
	{
		operations->registerObject(extension, Operation::ObjCreated);
		registered = true;
		// If the editor restores a failed edit, it must undo only the constraint.
		operations->ignoreOperationChain(true);
		const auto restore_chain = qScopeGuard([&] { operations->ignoreOperationChain(false); });
		editor.applyDefinition();
	}
	catch(...)
	{
		model->removeExtension(extension);
		if(registered)
			operations->removeLastOperation();
		else
			delete extension;
		throw;
	}
}

QString validateStandardFieldsSpec(const QJsonObject &spec)
{
	const auto fields = spec.value("fields").toObject();
	if(spec.size() != 1 || fields.isEmpty())
		return QStringLiteral("Specify a nonempty fields object.");
	for(auto field = fields.constBegin(); field != fields.constEnd(); ++field)
	{
		const auto options = field.value().toObject();
		if(field.key().trimmed().isEmpty() || options.isEmpty())
			return QStringLiteral("A standard field requires a name and options.");
		for(auto option = options.constBegin(); option != options.constEnd(); ++option)
			if((option.key() != "enabled" && option.key() != "mandatory") || !option.value().isBool())
				return QStringLiteral("Standard field options are enabled and mandatory, each with a Boolean value.");
	}
	return {};
}

bool applyStandardFields(const QJsonObject &request, DatabaseModel *model, OperationList *operations, Table *table)
{
	const auto kind = Mdm::standardColumnKind(table);
	if(!kind)
		throw std::runtime_error("The selected module has no editable standard fields.");
	const auto groups = Mdm::optionalColumnGroups(*kind);
	const auto fields = request.value("spec-json").toObject().value("fields").toObject();
	for(auto field = fields.constBegin(); field != fields.constEnd(); ++field)
		if(std::none_of(groups.cbegin(), groups.cend(), [&field](const auto &group) {
			return group.names.front() == field.key() && group.enabled != &Mdm::ColumnOptions::changes;
		}))
			throw std::runtime_error("A selected standard field is not editable on this module.");

	std::vector<Mdm::OptionalColumnChange> changes;
	for(const auto &group : groups)
	{
		const auto &name = group.names.front();
		if(!fields.contains(name))
			continue;
		const auto options = fields.value(name).toObject();
		auto *column = table->getColumn(name);
		const auto enabled = options.value("enabled").toBool(column != nullptr);
		if(options.contains("mandatory") && (!group.effectivity || !enabled))
			throw std::runtime_error("Only an enabled effectivity field supports a mandatory setting.");

		const auto mandatory = group.effectivity && enabled ?
			std::optional<bool>(options.value("mandatory").toBool(column && column->isNotNull())) : std::nullopt;
		if(enabled != (column != nullptr) || (column && mandatory && column->isNotNull() != *mandatory))
			changes.push_back({group, enabled, mandatory});
	}
	if(changes.empty())
		return false;

	operations->startOperationChain(true);
	const auto finish = qScopeGuard([&] { operations->finishOperationChain(); });
	if(const auto error = Mdm::updateOptionalColumns(model, operations, table, *kind, changes); !error.isEmpty())
		throw std::runtime_error(error.toUtf8().constData());
	table->setModified(true);
	return true;
}

bool applyExternalAction(const QJsonObject &request, DatabaseModel *model, OperationList *operations,
						 Table *table, int scene_index)
{
	const auto action = request.value("action").toString();
	const auto schema_name = identifierName(request.value("schema").toString());
	auto *schema = model->getSchema(BaseObject::formatName(schema_name));
	if(action == "external.create" && !schema)
		throw MissingMdmObject("The selected schema was not found.");
	if((action == "external.update" || action == "external.remove") && !Mdm::isExternal(table))
		throw std::runtime_error("Select an External table.");
	if(action == "external.remove")
	{
		if(const auto error = Mdm::removeModule(model, operations, table); !error.isEmpty())
			throw std::runtime_error(error.toUtf8().constData());
		return true;
	}

	std::optional<QString> source_file, source_signature;
	if(request.contains("source-dbm"))
	{
		QString absolute;
		auto source = Mdm::loadExternalSource(request.value("source-dbm").toString(), absolute);
		if(!source)
			throw MissingMdmObject("The source .dbm file was not found.");
		auto *original = source->getTable(request.value("source-table").toString());
		if(!original)
			throw MissingMdmObject("The selected source table was not found.");
		if(action == "external.import")
		{
			if(!schema && original->getSchema()->getName() != schema_name)
				throw MissingMdmObject("The destination schema was not found.");
			const auto error = Mdm::importExternalTable(model, operations, schema, original, absolute, {}, scene_index);
			if(!error.isEmpty())
				throw std::runtime_error(error.toUtf8().constData());
			return true;
		}
		source_file = absolute;
		source_signature = original->getSignature();
	}

	Mdm::ExternalIdentity identity;
	if(table)
	{
		const auto saved = Mdm::editableExternalIdentity(table);
		if(!saved)
			throw std::runtime_error("The External table's identity cannot be edited.");
		identity = *saved;
	}
	identity.path = request.value("path-prefix").toString(identity.path);
	identity.name = request.value("name").toString(identity.name);
	identity.mnemonic = request.value("mnemonic").toString(identity.mnemonic);
	if(request.contains("kind"))
	{
		const auto kind = request.value("kind").toString();
		identity.kind = kind == "dictionary" ? Mdm::TableKind::Dictionary : kind == "enum" ? Mdm::TableKind::Enum :
						kind == "register" ? Mdm::TableKind::Register : Mdm::TableKind::Business;
	}
	const auto description = request.value("description").toString(table ? table->getDiagramDescription() : QString());
	const auto before = operations->getCurrentIndex();
	const auto error = table ? Mdm::applyExternalEdit(model, operations, table, identity, description,
													  table->getColumn(0)->getDiagramDescription(), source_file, source_signature) :
							   Mdm::createExternalTable(model, operations, schema, identity, description, {}, {}, scene_index);
	if(!error.isEmpty())
		throw std::runtime_error(error.toUtf8().constData());
	return !table || operations->getCurrentIndex() != before;
}

QString validateModuleCreationSpec(const QJsonObject &spec)
{
	const auto relationship = spec.value("relationship").toObject();
	if(spec.size() != 1 || relationship.isEmpty())
		return QStringLiteral("Specify a relationship object.");
	for(auto it = relationship.constBegin(); it != relationship.constEnd(); ++it)
	{
		const auto &key = it.key();
		const auto &value = it.value();
		if(((key == "kind" || key == "relatedTable" || key == "newModuleEnd" || key == "role") && value.isString()) ||
		   ((key == "mandatory" || key == "outsidePath") && value.isBool()))
			continue;
		return QStringLiteral("Invalid relationship property for module creation: %1.").arg(key);
	}
	const auto kind = relationshipKind(relationship.value("kind").toString());
	const auto endpoint = relationship.value("newModuleEnd").toString();
	if(!kind || (endpoint != "from" && endpoint != "to") || !qualifiedDomain(relationship.value("relatedTable").toString()).hasMatch())
		return QStringLiteral("Select the relationship kind, a qualified related table, and the new module's from or to endpoint.");
	if((relationship.contains("outsidePath") && kind != Mdm::Kind::Ownership) ||
	   (kind == Mdm::Kind::Membership && (relationship.contains("role") || relationship.contains("mandatory"))))
		return QStringLiteral("The relationship kind does not support a supplied property.");
	return {};
}

Table *applyModuleCreation(const QJsonObject &request, DatabaseModel *model, OperationList *operations, int scene_index)
{
	using Mdm::Kind;
	using Mdm::TableKind;
	auto *schema = model->getSchema(BaseObject::formatName(identifierName(request.value("schema").toString())));
	if(!schema)
		throw MissingMdmObject("The selected schema was not found.");
	Mdm::ModuleCreation definition;
	const auto kind = request.value("kind").toString();
	definition.kind = kind == "dictionary" ? TableKind::Dictionary : kind == "enum" ? TableKind::Enum :
					  kind == "register" ? TableKind::Register : kind == "namespace" ? TableKind::Namespace : TableKind::Business;
	definition.name = request.value("name").toString();
	definition.mnemonic = request.value("mnemonic").toString();
	definition.description = request.value("description").toString();
	const QPointF position(request.value("x").toDouble(), request.value("y").toDouble());
	if(request.contains("width"))
		definition.diagram_size = QSizeF(request.value("width").toDouble(), request.value("height").toDouble());
	const bool dictionary = definition.kind == TableKind::Dictionary;
	definition.fields = {dictionary, dictionary, dictionary, definition.kind == TableKind::Business};

	const auto relationship = request.value("spec-json").toObject().value("relationship").toObject();
	const auto link_kind = relationshipKind(relationship.value("kind").toString());
	const bool reverse = relationship.value("newModuleEnd") == "from";
	const bool outside_path = relationship.value("outsidePath").toBool();
	const bool structural = link_kind && *link_kind != Kind::Reference && !outside_path;
	auto *related = link_kind ? model->getTable(relationship.value("relatedTable").toString()) : nullptr;
	const auto related_module = Mdm::describe(related);
	if(link_kind && !related_module)
		throw MissingMdmObject("The related MDM module was not found.");
	if(!reverse && structural)
	{
		if(related->getSchema() != schema)
			throw std::runtime_error("A structural relationship requires both modules in the same schema.");
		definition.path = related_module->fullMnemonic();
	}
	if(request.contains("parent"))
	{
		auto *parent = model->getTable(request.value("parent").toString());
		const auto module = Mdm::describe(parent);
		if(!module)
			throw MissingMdmObject("The selected parent module was not found.");
		if(Mdm::isExternal(parent) || parent->getSchema() != schema ||
		   (!reverse && structural && parent != related))
			throw std::runtime_error("The parent is incompatible with the selected schema or relationship.");
		if((reverse || !structural) && definition.kind != TableKind::Namespace && !Mdm::isNamespace(parent))
			throw std::runtime_error("Choose a namespace for this module's parent.");
		definition.path = module->fullMnemonic();
	}
	definition.role = relationship.value("role").toString();
	definition.mandatory = relationship.value("mandatory").toBool(link_kind == Kind::Ownership || link_kind == Kind::Descriptive);
	if(link_kind && !reverse)
		definition.origin = Mdm::DragOrigin{related, *link_kind, outside_path};

	if(!reverse)
		return Mdm::createModule(model, operations, schema, position, scene_index, definition);

	const auto history_before = operations->getCurrentIndex();
	operations->startOperationChain(true);
	try
	{
		auto *created = Mdm::createModule(model, operations, schema, position, scene_index, definition);
		Mdm::applyModuleConnection(model, operations, *link_kind, created, related, definition.role,
								   definition.mandatory, outside_path);
		operations->finishOperationChain();
		return created;
	}
	catch(...)
	{
		operations->finishOperationChain();
		if(operations->getCurrentIndex() > history_before)
		{
			operations->undoOperation();
			operations->removeLastOperation();
		}
		throw;
	}
}

QJsonObject editStructure(const QJsonObject &request, ModelWidget &diagram, const QString &table_name)
{
	const auto action = request.value("action").toString();
	const bool relationship_edit = isRelationshipEdit(action);
	const bool declaration_edit = isDeclarationEdit(action);
	const bool preview = request.value("preview").toBool();
	const bool removing = action.endsWith(".remove");
	const bool module_geometry = action == "module.create" && (request.contains("x") || request.contains("width"));
	if(!preview && diagram.getOperationList()->isOperationChainStarted())
		return response(request, 3, "modeler_unavailable", "Modeler is editing the diagram.", &diagram);

	try
	{
		auto *model = diagram.getDatabaseModel();
		auto *target = model;
		auto *operations = diagram.getOperationList();
		std::unique_ptr<ModelWidget> rendered_snapshot;
		std::unique_ptr<DatabaseModel> snapshot;
		std::unique_ptr<OperationList> scratch_history;
		if(preview && module_geometry)
		{
			rendered_snapshot = std::make_unique<ModelWidget>();
			target = rendered_snapshot->getDatabaseModel();
			model->loadVerificationSnapshot(*target, diagram.getFilename(), true);
			operations = rendered_snapshot->getOperationList();
		}
		else if(preview)
		{
			snapshot = model->verificationSnapshot(diagram.getFilename(), true);
			target = snapshot.get();
			scratch_history = std::make_unique<OperationList>(target);
			operations = scratch_history.get();
		}
		const bool external_edit = isExternalEdit(action);
		const bool needs_table = !relationship_edit && !declaration_edit &&
								 action != "external.create" && action != "external.import" && action != "module.create";
		auto *table = needs_table ? target->getTable(table_name) : nullptr;
		if(needs_table && !table)
			return response(request, 4, "object_not_found", "The selected module was not found.", &diagram);
		if(table && !external_edit && (Mdm::isExternal(table) || Mdm::isLanguageExtension(table)))
			return response(request, 7, "validation_rejected", "Select an MDM module.", &diagram);

		const auto before = editDefinitions(*target, {}, true);

		bool changed = true;
		Table *created = nullptr;
		if(relationship_edit)
			changed = applyRelationshipEdit(request, target, operations);
		else if(declaration_edit)
			applyDeclarationEdit(request, target, operations);
		else if(external_edit)
			changed = applyExternalAction(request, target, operations, table, diagram.getActiveSceneIndex());
		else if(action == "module.create")
		{
			const auto scene_index = diagram.getActiveSceneIndex();
			const auto relationship = request.value("spec-json").toObject().value("relationship").toObject();
			if(!preview && relationship.value("newModuleEnd").toString() == "from")
			{
				// A reverse relationship is validated after inserting its new endpoint.
				// Test the combined edit before it can affect the live revision or redo history.
				auto trial = model->verificationSnapshot(diagram.getFilename(), true);
				OperationList trial_history(trial.get());
				applyModuleCreation(request, trial.get(), &trial_history, scene_index);
			}
			created = applyModuleCreation(request, target, operations, scene_index);
		}
		else if(isIndexEdit(action))
			applyIndexEdit(request, target, operations, table);
		else if(isConstraintEdit(action))
			applyConstraintEdit(request, target, operations, table);
		else if(action == "module.standard-fields")
			changed = applyStandardFields(request, target, operations, table);
		else if(action == "column.remove")
		{
			auto *column = table->getColumn(identifierName(request.value("column").toString()));
			if(!column)
				throw MissingMdmObject("The selected column was not found on the module.");
			Mdm::removeColumn(target, operations, column);
		}
		else if(action == "module.move")
		{
			auto *parent = request.contains("parent") ? target->getTable(request.value("parent").toString()) : nullptr;
			if(request.contains("parent") && !parent)
				return response(request, 4, "object_not_found", "The selected parent module was not found.", &diagram);
			changed = Mdm::moveModule(target, operations, table, parent);
		}
		else if(removing)
		{
			if(const auto error = Mdm::removeModule(target, operations, table); !error.isEmpty())
				return response(request, 7, "validation_rejected", error, &diagram);
		}
		else
		{
			Mdm::ModuleIdentityUpdate update;
			if(request.contains("name"))
				update.name = request.value("name").toString();
			if(request.contains("mnemonic"))
				update.mnemonic = request.value("mnemonic").toString();
			if(request.contains("description"))
				update.description = request.value("description").toString();
			if(request.contains("kind"))
				update.kind = request.value("kind").toString() == "business" ? Mdm::TableKind::Business : Mdm::TableKind::Register;
			changed = Mdm::updateModuleIdentity(target, operations, table, update);
		}
		QJsonArray changes;
		if(changed)
		{
			changes = verificationChanges(before, editDefinitions(*target, {}, true));
			if(rendered_snapshot)
				for(auto *scene : rendered_snapshot->getScenes())
					scene->refreshModuleMemberships();
			if(!preview)
			{
				for(auto *scene : diagram.getScenes())
					scene->refreshModuleMemberships();
				diagram.markMdmCliEdit();
				if(removing)
					emit diagram.s_objectRemoved();
				else
					emit diagram.s_objectModified();
			}
		}

		auto result = response(request, 0, "ok", {}, &diagram);
		result.insert("changes", changes);
		if(module_geometry)
		{
			if(const auto *view = dynamic_cast<const TableView *>(created->getOverlyingObject()))
			{
				const auto position = created->getPosition();
				const auto bounds = view->sceneBoundingRect();
				const QJsonObject geometry{{"x", position.x()}, {"y", position.y()},
					{"width", bounds.width()}, {"height", bounds.height()}};
				result.insert("data", QJsonObject{{"table", created->getSignature()}, {"geometry", geometry}});
			}
		}
		return result;
	}
	catch(Exception &error)
	{
		return response(request, 7, "validation_rejected", error.getErrorMessage(), &diagram);
	}
	catch(const MissingMdmObject &error)
	{
		return response(request, 4, "object_not_found", QString::fromUtf8(error.what()), &diagram);
	}
	catch(const std::runtime_error &error)
	{
		return response(request, 7, "validation_rejected", QString::fromUtf8(error.what()), &diagram);
	}
}

QJsonObject editHistory(const QJsonObject &request, ModelWidget &diagram)
{
	auto *model = diagram.getDatabaseModel();
	auto *operations = diagram.getOperationList();
	if(model->isProtected())
		return response(request, 7, "validation_rejected", "The model is protected.", &diagram);
	if(operations->isOperationChainStarted())
		return response(request, 3, "modeler_unavailable", "Modeler is editing the diagram.", &diagram);
	const bool redo = request.value("action") == "diagram.redo";
	const auto step = operations->historyStep(redo);
	if(step.empty())
		return response(request, 7, "validation_rejected", redo ? "There is no step to redo." : "There is no step to undo.", &diagram);

	QJsonArray changes;
	for(const auto &entry : step)
	{
		if(entry.oper_type == Operation::NoOperation)
			return response(request, 7, "validation_rejected", "The history step contains an unavailable object.", &diagram);
		QString action = entry.oper_type == Operation::ObjMoved ? QStringLiteral("move") : QStringLiteral("update");
		if(entry.oper_type == Operation::ObjCreated || entry.oper_type == Operation::ObjRemoved)
			action = (entry.oper_type == Operation::ObjCreated) == redo ? QStringLiteral("create") : QStringLiteral("remove");
		changes.append(QJsonObject{{"operation", action}, {"kind", BaseObject::getSchemaName(entry.obj_type)},
								  {"name", entry.obj_name}});
	}
	if(!request.value("preview").toBool())
	{
		try
		{
			if(redo)
				operations->redoOperation();
			else
				operations->undoOperation();
			for(auto *scene : diagram.getScenes())
				scene->refreshModuleMemberships();
			diagram.adjustSceneRect(false);
			diagram.markMdmCliEdit();
			emit diagram.s_objectModified();
		}
		catch(Exception &error)
		{
			return response(request, 7, "validation_rejected", error.getErrorMessage(), &diagram);
		}
	}
	auto result = response(request, 0, "ok", {}, &diagram);
	result.insert("changes", changes);
	result.insert("data", QJsonObject{{"basis", "history"}});
	return result;
}

VerificationDefinitions layoutDefinitions(ModelWidget &diagram, const QString &filename)
{
	VerificationDefinitions result;
	auto *model = diagram.getDatabaseModel();
	for(auto *object : *model->getObjectList(ObjectType::Table))
	{
		auto *table = static_cast<Table *>(object);
		const auto name = table->getSignature();
		const auto position = table->getPosition();
		result.insert("position " + name, QJsonObject{{"kind", "position"}, {"name", name}, {"table", name},
													 {"x", position.x()}, {"y", position.y()}});
	}
	for(const auto &item : model->diagramLayoutMetadata(filename))
	{
		auto entry = item.toObject();
		const auto name = entry.value("object").toString();
		const auto key = QStringLiteral("layout %1 %2 %3 %4").arg(entry.value("type").toInt()).arg(
			name, entry.value("fk-source").toString(), entry.value("fk-name").toString());
		entry.insert("kind", "layout");
		entry.insert("name", name);
		result.insert(key, entry);
	}
	return result;
}

struct LayoutLink
{
	BaseGraphicObject *object;
	BaseTableView *first, *second;
};

LayoutLink layoutLink(const QJsonObject &request, DatabaseModel *model)
{
	BaseGraphicObject *object = nullptr;
	BaseTableView *first = nullptr, *second = nullptr;
	if(request.contains("parent"))
	{
		auto *parent = model->getTable(request.value("parent").toString());
		auto *child = model->getTable(request.value("child").toString());
		if(!parent || !child || !Mdm::isModuleMembership(model, parent, child))
			throw MissingMdmObject("The selected module membership was not found.");
		object = child;
		first = dynamic_cast<BaseTableView *>(parent->getOverlyingObject());
		second = dynamic_cast<BaseTableView *>(child->getOverlyingObject());
	}
	else
	{
		auto *table = model->getTable(request.value("fk-table").toString());
		auto *key = table ? table->getConstraint(request.value("fk-constraint").toString()) : nullptr;
		auto *link = key && key->getConstraintType() == ConstraintType::ForeignKey ?
					 model->getRelationship(table, key->getReferencedTable(), key) : nullptr;
		if(!Mdm::describeLink(link))
			throw MissingMdmObject("The selected MDM foreign key relationship was not found.");
		object = link;
		auto *view = dynamic_cast<RelationshipView *>(link->getOverlyingObject());
		if(view)
		{
			first = view->getDiagramTable(BaseRelationship::SrcTable);
			second = view->getDiagramTable(BaseRelationship::DstTable);
		}
	}
	return {object, first, second};
}

bool applyLayoutAction(const QJsonObject &request, ModelWidget &diagram, ModelWidget &live)
{
	auto *model = diagram.getDatabaseModel();
	const auto action = request.value("action").toString();
	if(action == "layout.place" || action == "layout.resize" || action == "layout.fold")
	{
		auto *table = model->getTable(request.value("table").toString());
		if(!table)
			throw MissingMdmObject("The selected table was not found.");
		if(table->isProtected() || table->getSchema()->isProtected())
			throw std::runtime_error("The selected table is protected.");
		auto *view = dynamic_cast<TableView *>(table->getOverlyingObject());
		if(!view || !view->scene())
			throw std::runtime_error("The table is not on a diagram scene.");
		if(action == "layout.fold")
		{
			if(!view->isCatalogFoldable())
				throw std::runtime_error("Only a descriptive catalog connected to a module can be folded.");
			return diagram.setDiagramCatalogFolded(view, request.value("folded").toBool());
		}
		if(view->catalogParent())
			throw std::runtime_error("Unfold the catalog before changing its geometry.");
		if(action == "layout.place")
			return diagram.setTableDiagramGeometry(view, QPointF(request.value("x").toDouble(), request.value("y").toDouble()), {});
		return diagram.setTableDiagramGeometry(view, {}, QSizeF(request.value("width").toDouble(), request.value("height").toDouble()));
	}

	const auto link = layoutLink(request, model);
	const auto source = &diagram == &live ? link : layoutLink(request, live.getDatabaseModel());
	auto *object = link.object;
	auto *first = source.first;
	auto *second = source.second;
	if(object->isProtected() || (first && first->getUnderlyingObject()->isProtected()) ||
	   (second && second->getUnderlyingObject()->isProtected()))
		throw std::runtime_error("The selected link is protected.");
	if(action == "layout.reset-route")
		return diagram.setDiagramRoute(object, nullptr, nullptr, {});
	if(!first || !second || !first->scene() || first->scene() != second->scene() ||
	   !first->isVisible() || !second->isVisible())
		throw std::runtime_error("Both link endpoints must be visible on the same diagram scene.");
	std::vector<QPointF> points;
	for(const auto &point : request.value("spec-json").toObject().value("points").toArray())
	{
		const auto value = point.toObject();
		points.emplace_back(value.value("x").toDouble(), value.value("y").toDouble());
	}
	return diagram.setDiagramRoute(object, first, second, std::move(points));
}

QJsonObject editLayout(const QJsonObject &request, ModelWidget &diagram)
{
	if(diagram.getDatabaseModel()->isProtected())
		return response(request, 7, "validation_rejected", "The model is protected.", &diagram);
	if(diagram.getOperationList()->isOperationChainStarted())
		return response(request, 3, "modeler_unavailable", "Modeler is editing the diagram.", &diagram);

	try
	{
		const auto filename = diagram.getFilename();
		const bool preview = request.value("preview").toBool();
		std::unique_ptr<ModelWidget> snapshot;
		if(preview)
		{
			snapshot = std::make_unique<ModelWidget>();
			diagram.getDatabaseModel()->loadVerificationSnapshot(*snapshot->getDatabaseModel(), filename);
			for(auto *scene : snapshot->getScenes())
				scene->refreshModuleMemberships();
		}
		auto &target = snapshot ? *snapshot : diagram;
		const auto before = layoutDefinitions(target, filename);
		QJsonArray changes;
		if(applyLayoutAction(request, target, diagram))
		{
			changes = verificationChanges(before, layoutDefinitions(target, filename));
			if(!preview)
			{
				diagram.adjustSceneRect(false);
				diagram.markMdmCliEdit();
				emit diagram.s_objectModified();
			}
		}
		auto result = response(request, 0, "ok", {}, &diagram);
		result.insert("changes", changes);
		return result;
	}
	catch(const MissingMdmObject &error)
	{
		return response(request, 4, "object_not_found", QString::fromUtf8(error.what()), &diagram);
	}
	catch(const std::runtime_error &error)
	{
		return response(request, 7, "validation_rejected", QString::fromUtf8(error.what()), &diagram);
	}
	catch(Exception &error)
	{
		return response(request, 7, "validation_rejected", error.getErrorMessage(), &diagram);
	}
}

QJsonObject projectOpenDiagram(const QJsonObject &request, MainWindow &window, ModelWidget &diagram)
{
	const bool preview = request.value("preview").toBool();
	auto *model = diagram.getDatabaseModel();
	if(model->isProtected())
		return response(request, 7, "validation_rejected", "The model is protected.", &diagram);
	if(!diagram.isInteractive() || diagram.getOperationList()->isOperationChainStarted())
		return response(request, 3, "modeler_unavailable", "Modeler is editing the diagram.", &diagram);

	const QPointer<ModelWidget> source(&diagram);
	const auto revision = diagram.mdmEditRevision();
	try
	{
		QTemporaryDir workspace;
		if(!workspace.isValid())
			return response(request, 8, "io_error", "Could not create the Migration Projection workspace.", &diagram);

		auto before = verificationDefinitions(*model, {}, true);
		before.insert(registerDefinitions(model->getChangeRegister()));
		const auto operation = request.value("action").toString() == "projection.reset" ? "reset" : "update";
		const auto projection = Mdm::stageLiveProjection(&diagram, operation, request.value("connection-info").toString(),
														 translationColumns(request.value("roots").toString()), workspace.path());
		if(!source || source->mdmEditRevision() != revision)
			return response(request, 6, "stale_preview", "The diagram changed during Migration Projection.", source);

		QJsonArray diagnostics;
		for(const auto &finding : projection.report.value("findings").toArray())
		{
			auto diagnostic = finding.toObject();
			const auto severity = diagnostic.value("severity").toString().toLower();
			diagnostic.insert("severity", severity);
			diagnostic.insert("code", "projection_" + severity);
			diagnostics.append(diagnostic);
		}
		if(projection.filename.isEmpty())
		{
			auto result = response(request, 7, "validation_rejected", {}, source);
			result.insert("diagnostics", diagnostics);
			return result;
		}

		DatabaseModel projected;
		projected.createSystemObjects(false);
		projected.loadModel(projection.filename);
		auto after = verificationDefinitions(projected, {}, true);
		after.insert(registerDefinitions(projected.getChangeRegister()));
		const auto before_baseline = model->getMigrationProjection().value("baseline");
		const auto after_baseline = projected.getMigrationProjection().value("baseline");
		if(before_baseline != after_baseline)
		{
			before.insert("projection-baseline", QJsonObject{{"kind", "migration-baseline"}, {"name", "baseline"}, {"value", before_baseline}});
			after.insert("projection-baseline", QJsonObject{{"kind", "migration-baseline"}, {"name", "baseline"}, {"value", after_baseline}});
		}
		const auto changes = verificationChanges(before, after);
		ModelWidget *result_diagram = source;
		if(!preview)
		{
			if(!source || source->mdmEditRevision() != revision)
				return response(request, 6, "stale_preview", "The diagram changed during Migration Projection.", source);
			result_diagram = window.replaceProjectionCopy(source, projection.filename, true);
			if(!result_diagram)
				return response(request, 6, "stale_preview", "The diagram could not be replaced.", source);
		}

		auto result = response(request, 0, "ok", {}, result_diagram);
		result.insert("changes", changes);
		result.insert("diagnostics", diagnostics);
		result.insert("data", QJsonObject{{"previousBaseline", before_baseline}, {"targetBaseline", after_baseline},
										  {"roots", projection.report.value("roots")}});
		return result;
	}
	catch(Exception &error)
	{
		return response(request, 7, "validation_rejected", error.getErrorMessage(), source);
	}
	catch(const std::runtime_error &error)
	{
		return response(request, 7, "validation_rejected", QString::fromUtf8(error.what()), source);
	}
}

class LiveCliServer : public QObject
{
	MainWindow &window;
	QLocalServer server;
	QString registration;
	qint64 last_active = QDateTime::currentMSecsSinceEpoch();
	bool processing = false;

	bool eventFilter(QObject *watched, QEvent *event) override
	{
		if(watched == &window && event->type() == QEvent::WindowActivate)
			last_active = QDateTime::currentMSecsSinceEpoch();
		return QObject::eventFilter(watched, event);
	}

	QJsonObject dispatch(const QJsonObject &request)
	{
		const auto action = request.value("action").toString();
		if(action == "diagram.list")
		{
			QJsonArray diagrams;
			for(int i = 0; i < window.getModelCount(); ++i)
			{
				auto *model = window.getModel(i);
				auto info = describeDiagram(*model);
				const bool active = model == window.getCurrentModel();
				info.insert("active", active);
				info.insert("focused", active && window.isActiveWindow());
				info.insert("lastActive", active ? last_active : 0);
				diagrams.append(info);
			}
			auto result = response(request, 0, "ok");
			result.insert("data", QJsonObject{{"diagrams", diagrams}, {"focused", window.isActiveWindow()},
											  {"lastActive", last_active}});
			return result;
		}

		if(processing)
			return response(request, 3, "modeler_unavailable", "Modeler is processing another request.");
		if(auto *dialog = QApplication::activeModalWidget(); !isReadAction(action) && dialog && dialog->isVisible())
			return response(request, 3, "modeler_unavailable",
							QStringLiteral("A Modeler dialog is open (%1).").arg(dialog->objectName()));
		const QScopedValueRollback<bool> operation(processing, true);
		ModelWidget *diagram = nullptr;
		const auto session = request.value("targetSession").toString();
		const auto path = request.value("path").toString();
		int copies = 0, path_index = -1;
		for(int i = 0; i < window.getModelCount(); ++i)
		{
			auto *candidate = window.getModel(i);
			if(candidate->mdmEditSessionId() == session)
				diagram = candidate;
			if(!path.isEmpty() && samePath(canonicalPath(candidate->getFilename()), path))
			{
				path_index = i;
				++copies;
			}
		}
		if(copies > 1)
			return response(request, 5, "duplicate_diagram", "Leave exactly one copy of the diagram open.");
		if(action == "diagram.open" || action == "diagram.new")
		{
			const bool creating = action == "diagram.new";
			const auto base = request.value("from").toString();
			if(creating && (path_index >= 0 || hasFileAt(path)))
				return response(request, 8, "save_conflict", "The new diagram's path is already in use.");
			if((!creating && path_index < 0 && !QFileInfo(path).isFile()) ||
			   (creating && !base.isEmpty() && !QFileInfo(base).isFile()))
				return response(request, 4, "diagram_not_found", "The requested diagram file does not exist.");
			try
			{
				auto *opened = creating ? window.newMdmDiagram(path, base) : window.openMdmDiagram(path, path_index);
				return opened ? response(request, 0, "ok", {}, opened) :
								response(request, 4, "diagram_not_found", "The diagram could not be opened.");
			}
			catch(Exception &error)
			{
				return response(request, 8, "io_error", error.getErrorMessage());
			}
		}

		if(!diagram || !samePath(canonicalPath(diagram->getFilename()), path))
			return response(request, 6, "stale_preview", "The diagram session has changed.");

		auto *model = diagram->getDatabaseModel();
		const auto table_name = request.value("table").toString();
		auto *table = table_name.isEmpty() ? nullptr : dynamic_cast<Table *>(model->getObject(table_name, ObjectType::Table));
		if(!table_name.isEmpty() && !table)
			return response(request, 4, "object_not_found", "The selected table was not found.", diagram);

		if(action == "register.list")
		{
			const auto &change_register = model->getChangeRegister();
			QJsonArray entries;
			for(const auto &entry : change_register.entries(request.value("include-inactive").toBool()))
				entries.append(describeRegisterEntry(entry));
			auto result = response(request, 0, "ok", {}, diagram);
			result.insert("data", QJsonObject{{"enabled", change_register.isEnabled()}, {"entries", entries}});
			return result;
		}

		if(action == "diagram.inspect")
		{
			QJsonArray tables;
			for(auto *object : *model->getObjectList(ObjectType::Table))
			{
				auto *current = static_cast<Table *>(object);
				if(table && current != table)
					continue;
				QJsonArray columns;
				for(unsigned i = 0; i < current->getColumnCount(); ++i)
				{
					auto *field = current->getColumn(i);
					auto definition = describeColumn(*field);
					definition.insert("name", field->getName());
					columns.append(definition);
				}
				const auto *view = dynamic_cast<const TableView *>(current->getOverlyingObject());
				const auto position = current->getPosition();
				const auto size = view ? view->sceneBoundingRect().size() : current->getDiagramLayout().table_size;
				const QJsonObject geometry{{"x", position.x()}, {"y", position.y()},
					{"width", size.isValid() ? QJsonValue(size.width()) : QJsonValue()},
					{"height", size.isValid() ? QJsonValue(size.height()) : QJsonValue()}};
				tables.append(QJsonObject{{"name", current->getSignature()}, {"columns", columns}, {"geometry", geometry}});
			}
			auto result = response(request, 0, "ok", {}, diagram);
			result.insert("data", QJsonObject{{"tables", tables}});
			return result;
		}

		if(action == "diagram.verify")
			return verifyDiagram(request, *diagram, table_name);
		if(action != "diagram.save" && action != "column.add" && action != "column.update" && action != "column.remove" &&
		   action != "diagram.repair" && !isTranslationAction(action) && !isRegisterEdit(action) &&
		   !isModuleEdit(action) && !isRelationshipEdit(action) && !isProjectionEdit(action) &&
		   !isDeclarationEdit(action) && !isIndexEdit(action) && !isConstraintEdit(action) && !isExternalEdit(action) && !isHistoryAction(action) && !isLayoutAction(action))
			return response(request, 2, "invalid_request", "This MDM action is not available.", diagram);

		const bool preview = request.value("preview").toBool();
		if(!preview && (request.value("if-session").toString() != diagram->mdmEditSessionId() ||
					   request.value("if-revision").toInteger(-1) != diagram->mdmEditRevision()))
			return response(request, 6, "stale_preview", "The diagram revision no longer matches.", diagram);

		if(isHistoryAction(action))
			return editHistory(request, *diagram);
		if(isLayoutAction(action))
			return editLayout(request, *diagram);
		if(isProjectionEdit(action))
			return projectOpenDiagram(request, window, *diagram);
		if(isRegisterEdit(action))
			return editRegister(request, *diagram);
		if(isModuleEdit(action) || isRelationshipEdit(action) || isDeclarationEdit(action) ||
		   isIndexEdit(action) || isConstraintEdit(action) || isExternalEdit(action) || action == "column.remove")
			return editStructure(request, *diagram, table_name);

		if(action == "diagram.repair")
		{
			if(!preview && diagram->getOperationList()->isOperationChainStarted())
				return response(request, 3, "modeler_unavailable", "Modeler is editing the diagram.", diagram);
			return verifyDiagram(request, *diagram, table_name);
		}

		if(action == "diagram.save")
		{
			if(preview || diagram->getFilename().isEmpty())
				return response(request, 8, "save_conflict", "A diagram file path is required for saving.", diagram);
			if(diagram->hasNewMdmTarget() && hasFileAt(diagram->getFilename()))
				return response(request, 8, "save_conflict", "The new diagram's path is already in use.", diagram);
			try
			{
				diagram->saveModel(diagram->getFilename(), false);
				return response(request, 0, "ok", {}, diagram);
			}
			catch(Exception &error)
			{
				const bool conflict = diagram->hasNewMdmTarget() && hasFileAt(diagram->getFilename());
				return response(request, 8, conflict ? "save_conflict" : "io_error", error.getErrorMessage(), diagram);
			}
		}

		if(isTranslationAction(action))
		{
			const bool creating = action == "translation.create";
			const bool removing = action == "translation.remove";
			if(!table)
				return response(request, 2, "invalid_request", "A source table is required.", diagram);
			auto *extension = Mdm::languageExtensionOf(table);
			if(!creating && !extension)
				return response(request, 4, "object_not_found", "The source table has no language extension.", diagram);
			if(!preview && diagram->getOperationList()->isOperationChainStarted())
				return response(request, 3, "modeler_unavailable", "Modeler is editing the diagram.", diagram);

			const auto extension_name = extension ? extension->getSignature() : table->getSchema()->getName(true) + '.' +
				BaseObject::formatName(Mdm::translationTableName(table->getName()));
			auto columns = translationColumns(request.value("columns").toString());
			if(!creating && !removing)
			{
				const auto additions = translationColumns(request.value("add-columns").toString());
				const auto removals = translationColumns(request.value("remove-columns").toString());
				for(const auto &column : additions + removals)
					if(!Mdm::isTranslatableColumn(table, table->getColumn(column)))
						return response(request, 7, "validation_rejected",
										QStringLiteral("The column %1 is unavailable for translation.").arg(column), diagram);
				for(const auto &group : Mdm::optionalColumnGroups(Mdm::TableKind::Translation, table))
				{
					const auto &column = group.names.front();
					if(additions.contains(column) || (extension->getColumn(column) && !removals.contains(column)))
						columns << column;
				}
			}

			try
			{
				std::unique_ptr<DatabaseModel> snapshot;
				if(preview)
					snapshot = model->verificationSnapshot(diagram->getFilename(), true);
				auto *target = snapshot ? snapshot.get() : model;
				const auto before = editDefinitions(*target, extension_name);
				QString error;
				if(snapshot)
				{
					OperationList operations(target);
					auto *source = target->getTable(table_name);
					if(creating)
						Mdm::createLanguageExtension(target, &operations, source, columns, table->getPosition(),
													 diagram->getActiveSceneIndex());
					else if(removing)
						error = Mdm::removeLanguageExtension(target, &operations, target->getTable(extension_name));
					else
						Mdm::updateLanguageExtension(target, &operations, source, columns);
				}
				else if(removing)
					error = diagram->removeMdmLanguageExtension(extension);
				else
					diagram->setMdmLanguageColumns(table, columns, creating);
				if(!error.isEmpty())
					return response(request, 7, "validation_rejected", error, diagram);
				auto result = response(request, 0, "ok", {}, diagram);
				result.insert("changes", verificationChanges(before, editDefinitions(*target, extension_name)));
				return result;
			}
			catch(Exception &error)
			{
				return response(request, 7, "validation_rejected", error.getErrorMessage(), diagram);
			}
			catch(const std::runtime_error &error)
			{
				return response(request, 7, "validation_rejected", QString::fromUtf8(error.what()), diagram);
			}
		}

		if(action == "column.update")
		{
			auto *column = table ? table->getColumn(request.value("column").toString()) : nullptr;
			if(!column)
				return response(request, 4, "object_not_found", "The selected column was not found.", diagram);
			try
			{
				Mdm::ColumnUpdate update;
				if(request.contains("new-name"))
					update.name = request.value("new-name").toString();
				if(request.contains("mandatory"))
					update.mandatory = request.value("mandatory").toBool();
				if(request.contains("description"))
					update.description = request.value("description").toString();
				if(request.contains("default") || request.value("clear-default").toBool())
					update.default_value = request.value("default").toString();
				if(request.contains("type"))
					update.type = PgSqlType::parseString(request.value("type").toString());

				std::unique_ptr<DatabaseModel> snapshot;
				if(preview)
					snapshot = model->verificationSnapshot(diagram->getFilename(), true);
				auto *target = snapshot ? snapshot.get() : model;
				const auto before = editDefinitions(*target);
				QString error;
				if(snapshot)
				{
					OperationList operations(target);
					bool changed = false;
					auto *field = target->getTable(table_name)->getColumn(column->getName());
					error = Mdm::updateColumn(target, &operations, field, update, changed);
				}
				else
					error = diagram->updateMdmColumn(column, update);
				if(!error.isEmpty())
					return response(request, 7, "validation_rejected", error, diagram);
				auto result = response(request, 0, "ok", {}, diagram);
				result.insert("changes", verificationChanges(before, editDefinitions(*target)));
				return result;
			}
			catch(Exception &error)
			{
				return response(request, 7, "validation_rejected", error.getErrorMessage(), diagram);
			}
		}

		if(!table || !request.value("column").isString() || !request.value("type").isString())
			return response(request, 2, "invalid_request", "A table, column and type are required.", diagram);

		try
		{
			Mdm::NewColumn definition {request.value("column").toString(),
				PgSqlType::parseString(request.value("type").toString()), request.value("mandatory").toBool(),
				request.value("description").toString(), request.value("default").toString()};
			const auto failure = Mdm::prepareNewColumn(model, table, definition);
			if(!failure.isEmpty())
				return response(request, 7, "validation_rejected", failure, diagram);
			auto snapshot = preview ? model->verificationSnapshot(diagram->getFilename(), true) : nullptr;
			auto *target = snapshot ? snapshot.get() : model;
			auto *edited_table = snapshot ? target->getTable(table_name) : table;
			const bool ordinal = Mdm::standardColumnKind(edited_table) == Mdm::TableKind::Dictionary && definition.name == "ordinal";
			auto &change_register = target->getChangeRegister();
			change_register.refresh();
			const auto before = ordinal ? editDefinitions(*target) : registerDefinitions(change_register);
			QString error;
			if(snapshot)
			{
				OperationList operations(target);
				error = Mdm::addColumn(target, &operations, edited_table, definition);
			}
			else
				error = diagram->addMdmColumn(table, definition);
			if(!error.isEmpty())
				return response(request, 7, "validation_rejected", error, diagram);
			QJsonArray changes;
			if(ordinal)
				changes = verificationChanges(before, editDefinitions(*target));
			else
			{
				const auto after = describeColumn(*edited_table->getColumn(definition.name));
				changes.append(QJsonObject{{"operation", "create"}, {"kind", "column"},
										   {"table", edited_table->getSignature()}, {"name", definition.name},
										   {"before", QJsonValue()}, {"after", after}});
				change_register.refresh();
				for(const auto &change : verificationChanges(before, registerDefinitions(change_register)))
					changes.append(change);
			}
			auto result = response(request, 0, "ok", {}, diagram);
			result.insert("changes", changes);
			return result;
		}
		catch(Exception &error)
		{
			return response(request, 7, "validation_rejected", error.getErrorMessage(), diagram);
		}
	}

	void acceptConnections()
	{
		while(auto *socket = server.nextPendingConnection())
		{
			connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
			QTimer::singleShot(ProjectionTimeoutMs + TimeoutMs, socket, &QLocalSocket::abort);
			socket->setReadBufferSize(RequestLimit + 1);
			auto readRequest = [this, socket]() {
				if(socket->bytesAvailable() > RequestLimit)
				{
					socket->disconnectFromServer();
					return;
				}
				if(!socket->canReadLine())
					return;
				QObject::disconnect(socket, nullptr, this, nullptr);
				const auto request = QJsonDocument::fromJson(socket->readLine()).object();
				const QPointer<QLocalSocket> connection(socket);
				QMetaObject::invokeMethod(this, [this, connection, request]() {
					if(!connection)
						return;
					QJsonObject result;
					try
					{
						result = dispatch(request);
					}
					catch(Exception &error)
					{
						result = response(request, 1, "internal_error", error.getErrorMessage());
					}
					if(connection)
					{
						connection->write(frame(result));
						connection->flush();
					}
				}, Qt::QueuedConnection);
			};
			connect(socket, &QLocalSocket::readyRead, this, readRequest);
			readRequest();
		}
	}

public:
	explicit LiveCliServer(MainWindow &window) : QObject(&window), window(window)
	{
		const auto directory = sessionDirectory();
		if(!QDir().mkpath(directory))
			return;

		const auto name = QStringLiteral("pgmodeler-mdm-") + QUuid::createUuid().toString(QUuid::Id128);
		server.setSocketOptions(QLocalServer::UserAccessOption);
		if(!server.listen(name))
			return;

		QFile entry(QDir(directory).filePath(name + ".session"));
		if(!entry.open(QIODevice::WriteOnly | QIODevice::NewOnly))
		{
			server.close();
			return;
		}
		registration = entry.fileName();
		window.installEventFilter(this);
		connect(&window, &MainWindow::s_currentModelChanged, this, [this]() { last_active = QDateTime::currentMSecsSinceEpoch(); });
		connect(&server, &QLocalServer::newConnection, this, [this]() { acceptConnections(); });
	}

	~LiveCliServer() override
	{
		if(!registration.isEmpty())
			QFile::remove(registration);
	}
};

enum class ExchangeStatus { Ok, Absent, Failed };

ExchangeStatus exchange(const QString &endpoint, const QJsonObject &request, QJsonObject &reply, int timeout = TimeoutMs)
{
	QLocalSocket socket;
	QDeadlineTimer deadline(timeout);
	socket.connectToServer(endpoint);
	if(!socket.waitForConnected(timeout))
	{
		if(socket.error() == QLocalSocket::ServerNotFoundError || socket.error() == QLocalSocket::ConnectionRefusedError)
			return ExchangeStatus::Absent;
		return ExchangeStatus::Failed;
	}
	if(socket.write(frame(request)) < 0)
		return ExchangeStatus::Failed;
	while(socket.bytesToWrite() > 0)
		if(deadline.hasExpired() || !socket.waitForBytesWritten(static_cast<int>(deadline.remainingTime())))
			return ExchangeStatus::Failed;
	QByteArray answer;
	while(true)
	{
		answer += socket.readAll();
		if(answer.endsWith('\n'))
			break;
		if(deadline.hasExpired() || !socket.waitForReadyRead(static_cast<int>(deadline.remainingTime())))
		{
			answer += socket.readAll();
			break;
		}
	}
	reply = QJsonDocument::fromJson(answer).object();
	return reply.value("exitCode").isDouble() ? ExchangeStatus::Ok : ExchangeStatus::Failed;
}

struct Inventory
{
	QJsonArray diagrams;
	QString preferred_endpoint;
	bool focused = false;
	qint64 last_active = 0;
};

bool discover(Inventory &inventory)
{
	const auto directory = QDir(sessionDirectory());
	for(const auto &entry : directory.entryInfoList({"pgmodeler-mdm-*.session"}, QDir::Files | QDir::NoSymLinks))
	{
		const auto endpoint = entry.completeBaseName();
		QJsonObject reply;
		const auto status = exchange(endpoint, {{"action", "diagram.list"}}, reply);
		if(status == ExchangeStatus::Absent)
		{
			QFile::remove(entry.absoluteFilePath());
			continue;
		}
		if(status == ExchangeStatus::Failed || !reply.value("ok").toBool())
			return false;

		const auto data = reply.value("data").toObject();
		const bool focused = data.value("focused").toBool();
		const auto last_active = data.value("lastActive").toInteger();
		if(inventory.preferred_endpoint.isEmpty() || (focused && !inventory.focused) ||
		   (focused == inventory.focused && last_active > inventory.last_active))
		{
			inventory.preferred_endpoint = endpoint;
			inventory.focused = focused;
			inventory.last_active = last_active;
		}
		for(const auto &diagram : data.value("diagrams").toArray())
		{
			auto described = diagram.toObject();
			described.insert("instanceId", endpoint);
			inventory.diagrams.append(described);
		}
	}
	return true;
}

bool startEditor()
{
	const QDir directory(QCoreApplication::applicationDirPath());
#ifdef Q_OS_WIN
	const auto executable = directory.filePath("pgmodeler.exe");
#elif defined(Q_OS_MACOS)
	const auto installed = directory.filePath("pgmodeler");
	const auto executable = QFileInfo(installed).isExecutable() ? installed :
							   directory.filePath("../../../pgmodeler.app/Contents/MacOS/pgmodeler");
#else
	const auto executable = directory.filePath("pgmodeler");
#endif
	QProcess process;
	process.setProgram(executable);
	process.setStandardOutputFile(QProcess::nullDevice());
	process.setStandardErrorFile(QProcess::nullDevice());
	return process.startDetached();
}

QJsonObject duplicateResponse(const QJsonObject &request, const QJsonArray &copies)
{
	auto result = response(request, 5, "duplicate_diagram", "Leave exactly one copy of the diagram open.");
	result.insert("data", QJsonObject{{"copies", copies}});
	return result;
}

QJsonObject forward(QJsonObject request)
{
	const auto action = request.value("action").toString();
	const bool creating = action == "diagram.new";
	const bool opening = action == "diagram.open";
	const bool establishing = opening || creating;
	const auto requested = canonicalPath(request.value("diagram").toString());
	if(creating)
		request.insert("from", canonicalPath(request.value("from").toString()));
	QLockFile open_lock(QDir(sessionDirectory()).filePath("open.lock"));
	if(establishing && (!QDir().mkpath(sessionDirectory()) || !open_lock.tryLock(OpenTimeoutMs)))
		return response(request, 3, "modeler_unavailable", "Another diagram open operation is in progress.");

	Inventory inventory;
	if(!discover(inventory))
		return response(request, 3, "transport_timeout", "Could not check the open Modeler instances.");
	if(action == "diagram.list")
	{
		auto result = response(request, 0, "ok");
		result.insert("data", QJsonObject{{"diagrams", inventory.diagrams}});
		return result;
	}

	QJsonObject target;
	for(const auto &value : inventory.diagrams)
	{
		const auto candidate = value.toObject();
		if(!requested.isEmpty())
		{
			if(samePath(candidate.value("path").toString(), requested))
				target = candidate;
		}
		else if(candidate.value("active").toBool() &&
				(target.isEmpty() || (candidate.value("focused").toBool() && !target.value("focused").toBool()) ||
				 (candidate.value("focused") == target.value("focused") &&
				  candidate.value("lastActive").toInteger() > target.value("lastActive").toInteger())))
			target = candidate;
	}

	const auto path = target.isEmpty() ? requested : target.value("path").toString();
	QJsonArray copies;
	if(!path.isEmpty())
		for(const auto &value : inventory.diagrams)
			if(samePath(value.toObject().value("path").toString(), path))
				copies.append(value);
	if(copies.size() > 1)
		return duplicateResponse(request, copies);

	if(!establishing && target.isEmpty())
		return response(request, 4, "diagram_not_found", "Open the target diagram in Modeler.");
	if(creating && (!target.isEmpty() || hasFileAt(path)))
		return response(request, 8, "save_conflict", "The new diagram's path is already in use.");
	const auto base = request.value("from").toString();
	if((opening && target.isEmpty() && !QFileInfo(path).isFile()) ||
	   (creating && !base.isEmpty() && !QFileInfo(base).isFile()))
		return response(request, 4, "diagram_not_found", "The requested diagram file does not exist.");

	auto endpoint = target.value("instanceId").toString();
	if(establishing && endpoint.isEmpty())
	{
		endpoint = inventory.preferred_endpoint;
		if(endpoint.isEmpty())
		{
			if(!startEditor())
				return response(request, 3, "modeler_unavailable", "Could not start Modeler.");
			QElapsedTimer startup;
			startup.start();
			do
			{
				QThread::msleep(100);
				inventory = {};
				if(discover(inventory))
					endpoint = inventory.preferred_endpoint;
			} while(endpoint.isEmpty() && startup.elapsed() < OpenTimeoutMs);
			if(endpoint.isEmpty())
				return response(request, 3, "transport_timeout", "Modeler did not start its diagram session in time.");
		}
	}

	request.insert("targetSession", target.value("sessionId"));
	request.insert("path", path);
	QJsonObject reply;
	const bool needs_snapshot = establishing || action == "diagram.verify" || action == "diagram.repair" ||
		action == "column.update" || action == "column.remove" || isTranslationAction(action) || isRegisterEdit(action) || isModuleEdit(action) ||
		isRelationshipEdit(action) || isDeclarationEdit(action) || isIndexEdit(action) || isConstraintEdit(action) ||
		isExternalEdit(action) || isLayoutAction(action) || action == "column.add";
	const int timeout = isProjectionEdit(action) ? ProjectionTimeoutMs : (needs_snapshot ? OpenTimeoutMs : TimeoutMs);
	if(exchange(endpoint, request, reply, timeout) != ExchangeStatus::Ok)
		return response(request, 3, "transport_timeout", "The selected Modeler instance did not respond.");
	return reply;
}

QJsonObject parseAndRun(const QStringList &arguments)
{
	const auto action = arguments.value(0);
	const QJsonObject base {{"action", action}};
	QStringList allowed;
	if(action == "diagram.open")
		allowed = {"diagram"};
	else if(action == "diagram.new")
		allowed = {"diagram", "from"};
	else if(action == "diagram.inspect" || action == "diagram.verify")
		allowed = {"diagram", "table"};
	else if(action == "register.list")
		allowed = {"diagram", "include-inactive"};
	else if(isRegisterEdit(action))
	{
		allowed = {"diagram", "preview", "if-session", "if-revision"};
		if(action == "register.draft")
			allowed << "table" << "draft" << "column";
		else if(action != "register.instruction.add")
			allowed << "entry";
		if(action == "register.instruction.add" || action == "register.instruction.set")
			allowed << "text";
		else if(action == "register.move")
			allowed << "before" << "after";
	}
	else if(action == "module.create")
		allowed = {"diagram", "schema", "kind", "name", "mnemonic", "parent", "description", "spec-json",
				   "x", "y", "width", "height", "preview", "if-session", "if-revision"};
	else if(isModuleEdit(action))
	{
		allowed = {"diagram", "table", "preview", "if-session", "if-revision"};
		if(action == "module.update")
			allowed << "name" << "mnemonic" << "kind" << "description";
		else if(action == "module.move")
			allowed << "parent" << "to-root";
		else if(action == "module.standard-fields")
			allowed << "spec-json";
	}
	else if(isRelationshipEdit(action))
	{
		allowed = {"diagram", "preview", "if-session", "if-revision"};
		if(action != "relationship.create")
			allowed << "parent" << "child" << "fk-table" << "fk-constraint";
		if(action != "relationship.remove")
			allowed << "from" << "to" << "kind" << "role" << "mandatory" << "outside-path";
	}
	else if(isDeclarationEdit(action))
	{
		const bool schema = action.startsWith("schema.");
		allowed = {"diagram", "preview", "if-session", "if-revision", schema ? "schema" : "domain"};
		if(!action.endsWith(".remove"))
		{
			if(action.endsWith(".update"))
				allowed << "new-name";
			if(schema)
				allowed << "description";
			else
				allowed << "type" << "mandatory" << "default" << "clear-default" << "spec-json";
		}
	}
	else if(isExternalEdit(action))
	{
		allowed = {"diagram", "preview", "if-session", "if-revision"};
		if(action == "external.create" || action == "external.import")
			allowed << "schema";
		else
			allowed << "table";
		if(action == "external.create" || action == "external.update")
			allowed << "name" << "mnemonic" << "kind" << "path" << "description";
		if(action == "external.import" || action == "external.update")
			allowed << "source-dbm" << "source-table";
	}
	else if(isConstraintEdit(action))
	{
		allowed = {"diagram", "table", "constraint", "preview", "if-session", "if-revision"};
		if(action != "constraint.remove")
			allowed << "columns" << "expression" << "preset" << "minimum" << "maximum" << "nulls-not-distinct" <<
					   "lower-column" << "upper-column" << "partition-columns" << "spec-json";
		if(action == "constraint.create")
			allowed << "kind";
		if(action == "constraint.update")
			allowed << "new-name";
	}
	else if(isIndexEdit(action))
	{
		allowed = {"diagram", "table", "index", "preview", "if-session", "if-revision"};
		if(action != "index.remove")
			allowed << "spec-json";
		if(action == "index.update")
			allowed << "new-name";
	}
	else if(isProjectionEdit(action))
		allowed = {"diagram", "connection-info", "roots", "preview", "if-session", "if-revision"};
	else if(isLayoutAction(action))
	{
		allowed = {"diagram", "preview", "if-session", "if-revision"};
		if(action == "layout.route" || action == "layout.reset-route")
		{
			allowed << "parent" << "child" << "fk-table" << "fk-constraint";
			if(action == "layout.route")
				allowed << "spec-json";
		}
		else
		{
			allowed << "table";
			if(action == "layout.fold")
				allowed << "folded";
			else if(action == "layout.resize")
				allowed << "width" << "height";
			else
				allowed << "x" << "y";
		}
	}
	else if(isHistoryAction(action))
		allowed = {"diagram", "preview", "if-session", "if-revision"};
	else if(action == "diagram.save")
		allowed = {"diagram", "if-session", "if-revision"};
	else if(action == "diagram.repair" || isTranslationAction(action))
	{
		allowed = {"diagram", "table", "preview", "if-session", "if-revision"};
		if(action == "translation.create")
			allowed << "columns";
		else if(action == "translation.update")
			allowed << "add-columns" << "remove-columns";
	}
	else if(action == "column.add")
		allowed = {"diagram", "table", "column", "type", "mandatory", "description", "default", "preview", "if-session", "if-revision"};
	else if(action == "column.remove")
		allowed = {"diagram", "table", "column", "preview", "if-session", "if-revision"};
	else if(action == "column.update")
		allowed = {"diagram", "table", "column", "type", "new-name", "mandatory", "description", "default", "clear-default",
				   "preview", "if-session", "if-revision"};
	else if(action != "diagram.list")
		return response(base, 2, "invalid_request", "This MDM action is not available.");

	QCommandLineParser parser;
	for(const auto &flag : allowed)
	{
		QCommandLineOption option(flag);
		if(flag != "preview" && flag != "include-inactive" && flag != "clear-default" && flag != "to-root")
			option.setValueName("value");
		parser.addOption(option);
	}
	if(!parser.parse(arguments) || !parser.positionalArguments().isEmpty())
		return response(base, 2, "invalid_request", parser.errorText().isEmpty() ? "Unexpected positional argument." : parser.errorText());

	QJsonObject request = base;
	for(const auto &flag : parser.optionNames())
	{
		if(parser.optionNames().count(flag) > 1)
			return response(base, 2, "invalid_request", "Parameters must not be repeated.");
		if(flag == "preview" || flag == "include-inactive" || flag == "clear-default" || flag == "to-root")
			request.insert(flag, true);
		else
			request.insert(flag == "path" ? "path-prefix" : flag, parser.value(flag));
	}
	if(request.contains("mandatory"))
	{
		const auto value = request.value("mandatory").toString();
		if(value != "true" && value != "false")
			return response(base, 2, "invalid_request", "Mandatory must be true or false.");
		request.insert("mandatory", value == "true");
	}
	if((action == "diagram.open" || action == "diagram.new") && parser.value("diagram").isEmpty())
		return response(base, 2, "invalid_request", "A diagram path is required.");
	if(action == "column.add" && (parser.value("table").isEmpty() || parser.value("column").isEmpty() || parser.value("type").isEmpty()))
		return response(base, 2, "invalid_request", "A table, column and type are required.");

	if((action == "column.update" || action == "column.remove") &&
	   (parser.value("table").isEmpty() || parser.value("column").isEmpty()))
		return response(base, 2, "invalid_request", "A table and column are required.");
	if(action == "column.update")
	{
		if(request.contains("default") && request.contains("clear-default"))
			return response(base, 2, "invalid_request", "A default and a request to clear it are mutually exclusive.");
		if(!request.contains("type") && !request.contains("new-name") && !request.contains("mandatory") &&
		   !request.contains("description") && !request.contains("default") && !request.contains("clear-default"))
			return response(base, 2, "invalid_request", "At least one new column property is required.");
	}

	if(isTranslationAction(action))
	{
		if(parser.value("table").isEmpty())
			return response(base, 2, "invalid_request", "A source table is required.");
		if(action == "translation.create" && !parser.isSet("columns"))
			return response(base, 2, "invalid_request", "The columns parameter is required.");
		if(action == "translation.update" && !parser.isSet("add-columns") && !parser.isSet("remove-columns"))
			return response(base, 2, "invalid_request", "Specify columns to add or remove.");

		QSet<QString> selected;
		for(const auto &flag : {QStringLiteral("columns"), QStringLiteral("add-columns"), QStringLiteral("remove-columns")})
		{
			if(!request.contains(flag))
				continue;
			const auto names = translationColumns(request.value(flag).toString());
			if(names.isEmpty() && flag != "columns")
				return response(base, 2, "invalid_request", "A column list for an update cannot be empty.");
			for(const auto &name : names)
			{
				if(name.isEmpty() || selected.contains(name))
					return response(base, 2, "invalid_request", "Column lists must contain distinct non-empty names.");
				selected.insert(name);
			}
		}
	}

	if(isRegisterEdit(action))
	{
		if(action == "register.draft")
		{
			const auto value = parser.value("draft");
			if(parser.value("table").isEmpty() || (value != "true" && value != "false"))
				return response(base, 2, "invalid_request", "A table and a draft value of true or false are required.");
			request.insert("draft", value == "true");
		}
		else if(action != "register.instruction.add" && parser.value("entry").isEmpty())
			return response(base, 2, "invalid_request", "A change-register entry is required.");
		if(action == "register.instruction.add" && parser.value("text").trimmed().isEmpty())
			return response(base, 2, "invalid_request", "A non-blank instruction is required.");
		if(action == "register.instruction.set" && !parser.isSet("text"))
			return response(base, 2, "invalid_request", "Instruction text is required.");
		if(action == "register.move" && (parser.isSet("before") == parser.isSet("after") ||
										(parser.value("before").isEmpty() && parser.value("after").isEmpty())))
			return response(base, 2, "invalid_request", "Select one destination using before or after.");
	}

	if(action == "module.create")
	{
		if(parser.value("schema").isEmpty() || parser.value("name").isEmpty() || parser.value("mnemonic").isEmpty())
			return response(base, 2, "invalid_request", "Specify the new module's schema, name and mnemonic.");
		const auto kind = request.value("kind").toString().toLower();
		if(kind != "business" && kind != "dictionary" && kind != "enum" && kind != "register" && kind != "namespace")
			return response(base, 2, "invalid_request", "Select Business, Dictionary, Enum, Register or Namespace.");
		request.insert("kind", kind);
		for(const bool resize : {false, true})
			if(const auto error = readGeometryPair(request, resize, false); !error.isEmpty())
				return response(base, 2, "invalid_request", error);
	}
	else if(isModuleEdit(action))
	{
		if(parser.value("table").isEmpty())
			return response(base, 2, "invalid_request", "A module is required.");
		if(action == "module.standard-fields" && !parser.isSet("spec-json"))
			return response(base, 2, "invalid_request", "A standard fields specification is required.");
		if(action == "module.update" && !parser.isSet("name") && !parser.isSet("mnemonic") &&
		   !parser.isSet("description") && !parser.isSet("kind"))
			return response(base, 2, "invalid_request", "Specify at least one module property to update.");
		if(action == "module.move" && (parser.isSet("parent") == parser.isSet("to-root") ||
									  (parser.isSet("parent") && parser.value("parent").isEmpty())))
			return response(base, 2, "invalid_request", "Select one parent or request a move to the root.");
		const auto kind = request.value("kind").toString();
		if(request.contains("kind") && kind != "business" && kind != "register")
			return response(base, 2, "invalid_request", "An existing module can be converted only between Business and Register.");
	}

	if(isRelationshipEdit(action))
	{
		const auto kind = relationshipKind(request.value("kind").toString());
		if(request.contains("kind") && !kind)
			return response(base, 2, "invalid_request", "The relationship kind is invalid.");
		if(action == "relationship.create")
		{
			if(!kind || parser.value("from").isEmpty() || parser.value("to").isEmpty())
				return response(base, 2, "invalid_request", "A relationship kind and both endpoints are required.");
		}
		else
		{
			const bool logical = parser.isSet("parent") || parser.isSet("child");
			const bool physical = parser.isSet("fk-table") || parser.isSet("fk-constraint");
			if(logical == physical ||
			   (logical && (parser.value("parent").isEmpty() || parser.value("child").isEmpty())) ||
			   (physical && (parser.value("fk-table").isEmpty() || parser.value("fk-constraint").isEmpty())))
				return response(base, 2, "invalid_request", "Select one relationship using its membership or foreign key.");
		}
		if(parser.isSet("outside-path"))
		{
			const auto value = parser.value("outside-path");
			if(value != "true" && value != "false")
				return response(base, 2, "invalid_request", "Outside path must be true or false.");
			request.insert("outside-path", value == "true");
		}
	}

	if(isIndexEdit(action))
	{
		if(parser.value("table").trimmed().isEmpty() || parser.value("index").trimmed().isEmpty())
			return response(base, 2, "invalid_request", "Select a table and an independent index name.");
		if(action == "index.create" && !parser.isSet("spec-json"))
			return response(base, 2, "invalid_request", "An index specification is required.");
		if(action == "index.update" && !parser.isSet("spec-json") && !parser.isSet("new-name"))
			return response(base, 2, "invalid_request", "Specify at least one index property to update.");
	}

	if(isExternalEdit(action))
	{
		if(action == "external.create" || action == "external.import")
		{
			if(parser.value("schema").trimmed().isEmpty())
				return response(base, 2, "invalid_request", "Select the destination schema.");
		}
		else if(parser.value("table").trimmed().isEmpty())
			return response(base, 2, "invalid_request", "Select an External table.");
		if(action == "external.create" && (parser.value("name").isEmpty() || parser.value("mnemonic").isEmpty() ||
										   parser.value("kind").isEmpty()))
			return response(base, 2, "invalid_request", "Specify the External table name, mnemonic and kind.");
		if(request.contains("kind"))
		{
			const auto kind = request.value("kind").toString().toLower();
			if(kind != "business" && kind != "dictionary" && kind != "enum" && kind != "register")
				return response(base, 2, "invalid_request", "Select Business, Dictionary, Enum or Register.");
			request.insert("kind", kind);
		}
		const bool source_selected = request.contains("source-dbm") || request.contains("source-table") || action == "external.import";
		if(source_selected)
		{
			if(parser.value("source-dbm").isEmpty() || !qualifiedDomain(parser.value("source-table")).hasMatch())
				return response(base, 2, "invalid_request", "Specify a source .dbm and its qualified table name.");
			request.insert("source-dbm", QFileInfo(parser.value("source-dbm")).absoluteFilePath());
		}
		if(action == "external.update" && !source_selected && !parser.isSet("name") && !parser.isSet("mnemonic") &&
		   !parser.isSet("kind") && !parser.isSet("path") && !parser.isSet("description"))
			return response(base, 2, "invalid_request", "Specify at least one External table property to update.");
	}

	if(isConstraintEdit(action))
	{
		if(parser.value("table").trimmed().isEmpty() || parser.value("constraint").trimmed().isEmpty())
			return response(base, 2, "invalid_request", "Select a table and a constraint name.");
		const auto kind = request.value("kind").toString().toLower();
		if(action == "constraint.create")
		{
			if(kind != "check" && kind != "unique" && kind != "exclude")
				return response(base, 2, "invalid_request", "Choose check, unique or exclude for the constraint type.");
			request.insert("kind", kind);
		}
		if(action == "constraint.update" && !parser.isSet("new-name") && !parser.isSet("columns") &&
		   !parser.isSet("expression") && !parser.isSet("preset") && !parser.isSet("spec-json") && !parser.isSet("nulls-not-distinct"))
			return response(base, 2, "invalid_request", "Specify at least one constraint property to update.");
		if(request.contains("nulls-not-distinct"))
		{
			const auto value = request.value("nulls-not-distinct").toString();
			if(value != "true" && value != "false")
				return response(base, 2, "invalid_request", "Nulls-not-distinct must be true or false.");
			request.insert("nulls-not-distinct", value == "true");
		}
	}

	if(isLayoutAction(action))
	{
		if(action == "layout.route" || action == "layout.reset-route")
		{
			const bool membership = request.contains("parent") || request.contains("child");
			const bool physical = request.contains("fk-table") || request.contains("fk-constraint");
			if(membership == physical ||
			   (membership && (parser.value("parent").isEmpty() || parser.value("child").isEmpty())) ||
			   (physical && (parser.value("fk-table").isEmpty() || parser.value("fk-constraint").isEmpty())))
				return response(base, 2, "invalid_request", "Select one relationship by its membership or foreign key.");
			if(action == "layout.route" && !request.contains("spec-json"))
				return response(base, 2, "invalid_request", "Supply the diagram route points.");
		}
		else
		{
			if(parser.value("table").isEmpty())
				return response(base, 2, "invalid_request", "Select a table.");
			if(action == "layout.fold")
			{
				const auto folded = request.value("folded").toString();
				if(folded != "true" && folded != "false")
					return response(base, 2, "invalid_request", "Folded must be true or false.");
				request.insert("folded", folded == "true");
			}
			else
			{
				const bool resize = action == "layout.resize";
				if(const auto error = readGeometryPair(request, resize, true); !error.isEmpty())
					return response(base, 2, "invalid_request", error);
			}
		}
	}

	if(request.contains("spec-json"))
	{
		const auto filepath = parser.value("spec-json");
		QFile input(filepath == "-" ? QString() : filepath);
		if(!(filepath == "-" ? input.open(stdin, QIODevice::ReadOnly) : input.open(QIODevice::ReadOnly)))
			return response(base, 8, "io_error", "Could not read the specification.");
		const auto raw = input.read(RequestLimit + 1);
		const auto spec = QJsonDocument::fromJson(raw);
		if(raw.size() > RequestLimit || !spec.isObject())
			return response(base, 2, "invalid_request", "The specification must be a JSON object.");
		const auto definition = spec.object();
		if(isIndexEdit(action))
		{
			if(const auto error = validateIndexSpec(definition); !error.isEmpty())
				return response(base, 2, "invalid_request", error);
			if((action == "index.create" || definition.contains("keys")) && definition.value("keys").toArray().isEmpty())
				return response(base, 2, "invalid_request", "Specify at least one index key.");
		}
		else if(action == "layout.route")
		{
			const auto points = definition.value("points").toArray();
			if(definition.size() != 1 || points.size() < 2)
				return response(base, 2, "invalid_request", "Supply at least two route points.");
			for(const auto &point : points)
			{
				const auto xy = point.toObject();
				if(xy.size() != 2 || !xy.value("x").isDouble() || !xy.value("y").isDouble())
					return response(base, 2, "invalid_request", "Each route point requires numeric x and y values.");
			}
			if(points.first() == points.last())
				return response(base, 2, "invalid_request", "Choose distinct first and last route points.");
		}
		else if(action == "module.create")
		{
			if(const auto error = validateModuleCreationSpec(definition); !error.isEmpty())
				return response(base, 2, "invalid_request", error);
		}
		else if(action == "module.standard-fields")
		{
			if(const auto error = validateStandardFieldsSpec(definition); !error.isEmpty())
				return response(base, 2, "invalid_request", error);
		}
		else if(isConstraintEdit(action))
		{
			if(const auto error = validateExclusionSpec(definition); !error.isEmpty())
				return response(base, 2, "invalid_request", error);
		}
		else
		{
			const auto checks = definition.value("checks");
			if(definition.size() != 1 || (!checks.isObject() && !checks.isNull()))
				return response(base, 2, "invalid_request", "The domain specification must contain a checks object.");
			const auto values = checks.toObject();
			for(auto it = values.constBegin(); it != values.constEnd(); ++it)
				if(it.key().trimmed().isEmpty() || !it.value().isString() || it.value().toString().trimmed().isEmpty())
					return response(base, 2, "invalid_request", "A domain check requires a name and a SQL expression.");
		}
		request.insert("spec-json", definition);
	}

	if(isDeclarationEdit(action))
	{
		const bool schema = action.startsWith("schema.");
		const auto identifier = parser.value(schema ? "schema" : "domain");
		if(identifier.trimmed().isEmpty() || (!schema && !qualifiedDomain(identifier).hasMatch()))
			return response(base, 2, "invalid_request", "Select a schema or specify a domain as schema.name.");
		if(action == "domain.create" && parser.value("type").isEmpty())
			return response(base, 2, "invalid_request", "A domain base type is required.");
		if(parser.isSet("clear-default") && (parser.isSet("default") || action != "domain.update"))
			return response(base, 2, "invalid_request", "Use clear-default on an update without a default value.");
		if(action.endsWith(".update") && !parser.isSet("new-name") && !parser.isSet("description") &&
		   !parser.isSet("type") && !parser.isSet("mandatory") && !parser.isSet("default") &&
		   !parser.isSet("clear-default") && !parser.isSet("spec-json"))
			return response(base, 2, "invalid_request", "Specify at least one declaration property to update.");
	}

	if(isProjectionEdit(action))
	{
		if(parser.value("connection-info").isEmpty())
			return response(base, 2, "invalid_request", "A projection connection file is required.");
		request.insert("connection-info", QFileInfo(parser.value("connection-info")).absoluteFilePath());
	}

	if(action == "column.add" || action == "column.update" || action == "column.remove" || action == "diagram.save" ||
	   action == "diagram.repair" || isTranslationAction(action) || isRegisterEdit(action) ||
	   isModuleEdit(action) || isRelationshipEdit(action) || isProjectionEdit(action) ||
	   isDeclarationEdit(action) || isIndexEdit(action) || isConstraintEdit(action) || isExternalEdit(action) || isHistoryAction(action) || isLayoutAction(action))
	{
		bool valid = false;
		const auto revision = parser.value("if-revision").toLongLong(&valid);
		const bool preview = request.value("preview").toBool();
		if(preview && (request.contains("if-session") || request.contains("if-revision")))
			return response(request, 2, "invalid_request", "Preview and apply preconditions are mutually exclusive.");
		if(!preview)
		{
			if(parser.value("if-session").isEmpty() || !valid || revision < 0)
				return response(request, 2, "invalid_request", "A diagram session and revision are required.");
			request.insert("if-revision", revision);
		}
	}
	return forward(request);
}
}

void Mdm::startLiveCli(MainWindow &window)
{
	new LiveCliServer(window);
}

int Mdm::runLiveCli(const QStringList &arguments)
{
	auto result = parseAndRun(arguments);
	const auto exit_code = result.take("exitCode").toInt(1);
	const auto bytes = frame(result);
	std::fwrite(bytes.constData(), 1, static_cast<size_t>(bytes.size()), stdout);
	return exit_code;
}
