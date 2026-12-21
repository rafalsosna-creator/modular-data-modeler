/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#include "mdmprojection.h"
#include "connection.h"
#include "databasemodel.h"
#include "mdm.h"
#include "mdmchangeregister.h"
#include "mdmconstraints.h"
#include "mdmverification.h"
#include "mdmsystemoperators.h"
#include "mdmrelationshipform.h"
#include "modelwidget.h"
#include "resultset.h"
#include <QCommandLineParser>
#include <QDateTime>
#include <QDialog>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTabWidget>
#include <QTemporaryDir>
#include <algorithm>
#include <memory>
#include <stdexcept>

namespace
{
QString tr(const char *text)
{
	return QCoreApplication::translate("MdmProjection", text);
}

const auto temporary_draft_name = QStringLiteral("model.changes.dbm");

QString projectionBasename(ModelWidget *widget, const QString &operation)
{
	const auto basename = QFileInfo(widget->getFilename()).fileName();
	if(!basename.isEmpty())
		return basename;
	return operation == "reset" ? QStringLiteral("model.current.dbm") : temporary_draft_name;
}

[[noreturn]] void fail(const QString &message)
{
	throw std::runtime_error(message.toUtf8().constData());
}

void writeJson(const QString &filename, const QJsonObject &report)
{
	QSaveFile file(filename);
	if(!file.open(QIODevice::WriteOnly) || file.write(QJsonDocument(report).toJson()) < 0 || !file.commit())
		fail(tr("Could not write the report at %1.").arg(filename));
}

QJsonObject readJson(const QString &filename)
{
	QFile file(filename);
	QJsonParseError error;
	if(!file.open(QIODevice::ReadOnly))
		fail(tr("Could not read the connection file at %1.").arg(filename));
	const auto parsed = QJsonDocument::fromJson(file.readAll(), &error);
	if(error.error != QJsonParseError::NoError || !parsed.isObject())
		fail(tr("The connection file must contain one JSON object."));
	return parsed.object();
}

struct Options
{
	QString operation, project, input, output;
	QJsonObject connection;
	QStringList roots;
	bool continue_on_error = false;
	bool allow_bootstrap = false;
};

struct Report
{
	QJsonObject values;
	QJsonArray findings;
	QString level = "Info";

	explicit Report(const Options &options)
	{
		QJsonObject connection;
		for(const auto &key : {"host", "port", "database", "user", "sslmode", "sslrootcert"})
			if(options.connection.contains(key))
				connection[key] = options.connection.value(key);
		values = {{"operation", options.operation}, {"connection", connection},
				  {"executedAt", QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}, {"applied", false}};
	}

	void add(const QString &severity, const QString &message)
	{
		if(severity == "Error" || (severity == "Warning" && level == "Info"))
			level = severity;
		findings.append(QJsonObject{{"severity", severity}, {"message", message}});
	}

	QJsonObject json() const
	{
		auto result = values;
		result["severity"] = level;
		result["findings"] = findings;
		return result;
	}
};

QJsonDocument query(Connection &connection, const QString &sql)
{
	ResultSet result;
	connection.executeDMLCommand(sql, result);
	if(result.getTupleCount() != 1 || !result.accessTuple(ResultSet::FirstTuple))
		fail(tr("The projection query does not have exactly one result."));
	QJsonParseError error;
	auto json = QJsonDocument::fromJson(result.getColumnValue(0), &error);
	if(error.error != QJsonParseError::NoError || json.isNull())
		fail(tr("The projection returned invalid catalog metadata."));
	return json;
}

const QString catalog_query = QString::fromUtf8(R"SQL(
SELECT coalesce(jsonb_agg(jsonb_build_object(
 'schema', m.schema_name, 'name', m.table_name, 'id', m.module_id, 'key', m.key_name,
 'columns', (SELECT jsonb_agg(jsonb_build_object('name', a.attname,
     'type', CASE WHEN t.typtype = 'd' THEN format('%I.%I', tn.nspname, t.typname)
                  WHEN e.typtype = 'd' THEN format('%I.%I[]', en.nspname, e.typname)
                  ELSE format_type(a.atttypid, a.atttypmod) END, 'required', a.attnotnull,
     'generated', a.attgenerated <> '', 'identity', a.attidentity,
     'default', CASE WHEN a.attnum = 1 AND pg_get_serial_sequence(m.relation::regclass::text, a.attname) IS NOT NULL
                     THEN NULL ELSE pg_get_expr(d.adbin, d.adrelid) END) ORDER BY a.attnum)
   FROM pg_attribute a LEFT JOIN pg_attrdef d ON d.adrelid = a.attrelid AND d.adnum = a.attnum
   JOIN pg_type t ON t.oid = a.atttypid JOIN pg_namespace tn ON tn.oid = t.typnamespace
   LEFT JOIN pg_type e ON e.oid = t.typelem LEFT JOIN pg_namespace en ON en.oid = e.typnamespace
   WHERE a.attrelid = m.relation AND a.attnum > 0 AND NOT a.attisdropped),
 'constraints', (SELECT coalesce(jsonb_agg(jsonb_build_object('name', c.conname, 'kind', c.contype,
    'expression', pg_get_expr(c.conbin, c.conrelid), 'definition', pg_get_constraintdef(c.oid, true),
    'deferred', c.condeferrable, 'initiallyDeferred', c.condeferred,
    'exclusion', (SELECT jsonb_build_object('method', am.amname, 'predicate', pg_get_expr(i.indpred, i.indrelid),
        'elements', (SELECT jsonb_agg(jsonb_build_object('name', a.attname,
            'definition', pg_get_indexdef(i.indexrelid, k.ordinality::integer, true), 'operator', op.oprname,
            'operatorSchema', ns.nspname, 'left', format_type(op.oprleft, NULL), 'right', format_type(op.oprright, NULL))
            ORDER BY k.ordinality)
          FROM unnest(i.indkey) WITH ORDINALITY AS k(num, ordinality)
          JOIN pg_operator op ON op.oid = c.conexclop[k.ordinality]
          JOIN pg_namespace ns ON ns.oid = op.oprnamespace
          LEFT JOIN pg_attribute a ON a.attrelid = c.conrelid AND a.attnum = k.num))
        FROM pg_index i JOIN pg_class x ON x.oid = i.indexrelid JOIN pg_am am ON am.oid = x.relam
        WHERE i.indexrelid = c.conindid AND c.contype = 'x'),
    'nullsNotDistinct', coalesce((SELECT i.indnullsnotdistinct FROM pg_index i WHERE i.indexrelid = c.conindid), false),
    'columns', (SELECT jsonb_agg(a.attname ORDER BY k.ordinality)
       FROM unnest(c.conkey) WITH ORDINALITY AS k(num, ordinality)
       JOIN pg_attribute a ON a.attrelid = c.conrelid AND a.attnum = k.num))), '[]')
   FROM pg_constraint c WHERE c.conrelid = m.relation
     AND c.contype IN ('u','c','x') AND right(c.conname, 3) NOT IN ('_au','_ac','_ae')
     AND NOT (m.kind = 'l' AND c.contype = 'c' AND (right(c.conname, 2) = '_c' OR right(c.conname, 3) = '_sc'))),
 'indexes', (SELECT coalesce(jsonb_agg(jsonb_build_object('name', idx.relname, 'unique', i.indisunique,
     'method', am.amname, 'predicate', pg_get_expr(i.indpred, i.indrelid),
     'supported', i.indnatts = i.indnkeyatts AND idx.reloptions IS NULL AND idx.reltablespace = 0
         AND NOT i.indnullsnotdistinct AND NOT i.indisclustered AND NOT i.indisreplident,
     'elements', (SELECT jsonb_agg(jsonb_build_object('name', a.attname,
       'definition', pg_get_indexdef(i.indexrelid, k.ordinality::integer, true),
       'options', i.indoption[k.ordinality::integer - 1]) ORDER BY k.ordinality)
       FROM unnest(i.indkey) WITH ORDINALITY AS k(num, ordinality)
       LEFT JOIN pg_attribute a ON a.attrelid = i.indrelid AND a.attnum = k.num))), '[]')
   FROM pg_index i JOIN pg_class idx ON idx.oid = i.indexrelid JOIN pg_am am ON am.oid = idx.relam
   WHERE i.indrelid = m.relation AND right(idx.relname, 2) = '_i'
     AND NOT EXISTS (SELECT FROM pg_constraint c WHERE c.conindid = idx.oid)),
 'triggers', (SELECT coalesce(jsonb_agg(jsonb_build_object(
      'name', t.tgname, 'flags', t.tgtype, 'enabled', t.tgenabled, 'when', t.tgqual IS NOT NULL, 'definition', pg_get_triggerdef(t.oid, true),
      'function', p.proname, 'functionSchema', n.nspname, 'args', encode(t.tgargs,'hex'),
      'constraint', t.tgconstraint <> 0, 'old', t.tgoldtable, 'new', t.tgnewtable,
      'columns', (SELECT jsonb_agg(a.attname ORDER BY k.ordinality)
        FROM unnest(t.tgattr) WITH ORDINALITY AS k(num, ordinality)
        JOIN pg_attribute a ON a.attrelid = t.tgrelid AND a.attnum = k.num))), '[]')
     FROM pg_trigger t JOIN pg_proc p ON p.oid = t.tgfoid JOIN pg_namespace n ON n.oid = p.pronamespace
     WHERE t.tgrelid = m.relation AND NOT t.tgisinternal
       AND t.tgfoid <> 'public."stdmam_auditRow"()'::regprocedure)
) ORDER BY m.schema_name, m.table_name), '[]') FROM public."stdmam_modules"() m
)SQL");

const QString standalone_query = QString::fromUtf8(R"SQL(
SELECT coalesce(jsonb_agg(declaration ORDER BY declaration->>'schema', declaration->>'name'), '[]')
FROM (
    SELECT jsonb_build_object(
        'schema', n.nspname, 'name', c.relname, 'kind', 'sequence',
        'min', s.seqmin::text, 'max', s.seqmax::text, 'increment', s.seqincrement::text,
        'start', s.seqstart::text, 'cache', s.seqcache::text, 'cycle', s.seqcycle,
        'owner', (SELECT a.attname FROM pg_depend d JOIN pg_attribute a ON a.attrelid = d.refobjid AND a.attnum = d.refobjsubid
                  WHERE d.classid = 'pg_class'::regclass AND d.objid = c.oid AND d.refclassid = 'pg_class'::regclass AND d.deptype = 'a')
    ) AS declaration
    FROM pg_sequence s JOIN pg_class c ON c.oid = s.seqrelid JOIN pg_namespace n ON n.oid = c.relnamespace
    WHERE c.relname ~ '^([a-z][a-z0-9]{2})+_[a-z][A-Za-z0-9]*_s$' AND right(c.relname,4) <> '_l_s'
    UNION ALL
    SELECT jsonb_build_object('schema', schemaname, 'name', matviewname, 'kind', 'materialized-view',
                              'definition', definition, 'populated', ispopulated, 'tablespace', tablespace)
    FROM pg_matviews WHERE matviewname ~ '^([a-z][a-z0-9]{2})+_[a-z][A-Za-z0-9]*_mv$'
) objects
)SQL");

const QString domains_query = QString::fromUtf8(R"SQL(
WITH RECURSIVE domains AS (
    SELECT t.oid, 0 AS depth
    FROM pg_type t JOIN pg_type b ON b.oid = t.typbasetype
    WHERE t.typtype = 'd' AND b.typtype <> 'd'
    UNION ALL
    SELECT t.oid, parent.depth + 1
    FROM domains parent JOIN pg_type t ON t.typbasetype = parent.oid WHERE t.typtype = 'd'
)
SELECT coalesce(jsonb_agg(jsonb_build_object(
    'schema', n.nspname, 'name', t.typname,
    'base', CASE WHEN b.typtype = 'd' THEN format('%I.%I', bn.nspname, b.typname)
                 ELSE format_type(t.typbasetype, t.typtypmod) END,
    'default', pg_get_expr(t.typdefaultbin, 0), 'required', t.typnotnull,
    'collation', CASE WHEN t.typcollation <> b.typcollation THEN format('%I.%I', kn.nspname, k.collname) END,
    'checks', (SELECT coalesce(jsonb_object_agg(c.conname, pg_get_expr(c.conbin, 0)), '{}')
               FROM pg_constraint c WHERE c.contypid = t.oid AND c.contype = 'c')
) ORDER BY domains.depth, n.nspname, t.typname), '[]')
FROM domains JOIN pg_type t ON t.oid = domains.oid JOIN pg_namespace n ON n.oid = t.typnamespace
JOIN pg_type b ON b.oid = t.typbasetype JOIN pg_namespace bn ON bn.oid = b.typnamespace
LEFT JOIN pg_collation k ON k.oid = t.typcollation LEFT JOIN pg_namespace kn ON kn.oid = k.collnamespace
WHERE n.nspname NOT LIKE 'pg_%' AND n.nspname <> 'information_schema'
  AND NOT EXISTS (SELECT FROM pg_depend d WHERE d.classid = 'pg_type'::regclass
                  AND d.objid = t.oid AND d.deptype = 'e')
)SQL");

QString qualified(const QJsonObject &entry)
{
	return BaseObject::formatName(entry["schema"].toString()) + '.' + BaseObject::formatName(entry["name"].toString());
}

using ProjectionScope = QSet<QPair<QString, QString>>;
const QString zero_level = QStringLiteral("000000000000");

bool inScope(const QString &schema, const QString &id, const ProjectionScope &scope)
{
	return id.size() >= 3 && scope.contains({schema, id.left(3)});
}

QStringList rootMnemonics(const ProjectionScope &scope)
{
	QStringList roots;
	for(const auto &branch : scope)
		roots << branch.second;
	roots.removeDuplicates();
	roots.sort();
	return roots;
}

ProjectionScope modelScope(DatabaseModel &model, bool include_original)
{
	ProjectionScope scope;
	// A verified empty product has no namespace table from which to infer scope.
	const auto saved = model.getMigrationProjection();
	if(saved.value("baseline").toString() == zero_level)
		for(const auto &root : saved.value("roots").toArray())
			scope.insert({QStringLiteral("public"), root.toString()});
	for(auto *table : Mdm::rootModules(&model))
	{
		const auto schema = table->getSchema()->getName();
		scope.insert({schema, Mdm::describe(table)->mnemonic});
		if(include_original)
		{
			const auto original = model.getChangeRegister().originalKeyName(table);
			if(original.size() == 4 && original.endsWith('_'))
				scope.insert({schema, original.chopped(1)});
		}
	}
	return scope;
}

Schema *schemaFor(DatabaseModel &model, const QString &name)
{
	if(auto *schema = model.getSchema(name))
		return schema;
	auto schema = std::make_unique<Schema>();
	schema->setName(name);
	model.addSchema(schema.get());
	return schema.release();
}

std::unique_ptr<Table> makeTable(DatabaseModel &model, const QJsonObject &entry, int offset)
{
	auto table = std::make_unique<Table>();
	table->setName(entry["name"].toString());
	table->setSchema(schemaFor(model, entry["schema"].toString()));
	table->setPosition(QPointF(24 + offset * 24, 24 + offset * 24));
	for(const auto &value : entry["columns"].toArray())
	{
		const auto column = value.toObject();
		auto added = std::make_unique<Column>();
		added->setName(column["name"].toString());
		added->setType(PgSqlType::parseString(column["type"].toString()));
		added->setNotNull(column["required"].toBool());
		added->setDefaultValue(column["default"].toString());
		added->setGenerated(column["generated"].toBool());
		const auto identity = column["identity"].toString();
		if(!identity.isEmpty())
			added->setIdentityType(IdentityType(identity == "a" ? "ALWAYS" : "BY DEFAULT"));
		table->addColumn(added.get());
		added.release();
	}
	auto key = std::make_unique<Constraint>();
	key->setConstraintType(ConstraintType::PrimaryKey);
	key->setName(entry["key"].toString());
	key->addColumn(table->getColumn(0u), Constraint::SourceCols);
	table->addConstraint(key.get());
	key.release();
	return table;
}

bool automatic(Constraint *constraint)
{
	const auto name = constraint->getName();
	return constraint->getConstraintType() == ConstraintType::PrimaryKey ||
		constraint->getConstraintType() == ConstraintType::ForeignKey ||
		name.endsWith("_au") || name.endsWith("_ac") || name.endsWith("_ae");
}

void applyColumn(Column *column, Column *source)
{
	if(column->isIdentity() && !source->isIdentity())
		column->setIdentityType(IdentityType::Null);
	column->setType(source->getType());
	column->setNotNull(source->isNotNull());
	if(!column->getSequence())
	{
		if(source->isIdentity())
			column->setIdentityType(source->getIdentityType());
		else
		{
			column->setDefaultValue(source->getDefaultValue());
			column->setGenerated(source->isGenerated());
		}
	}
}

void reconcileTable(DatabaseModel &model, Table *table, Table *projected, bool reset, Mdm::ChangeRegister &reg, Report &report)
{
	if(!reset)
	{
		QStringList actions, warnings;
		reg.rebaseColumns(table, projected, actions, &warnings);
		for(const auto &action : actions)
			report.add("Info", action);
		for(const auto &warning : warnings)
			report.add("Warning", warning);
		return;
	}
	std::vector<Column *> removed;
	for(auto *object : *table->getObjectList(ObjectType::Column))
	{
		auto *column = static_cast<Column *>(object);
		if(auto *candidate = projected->getColumn(column->getName()))
			applyColumn(column, candidate);
		else if(!Mdm::isAuditColumn(column->getName()))
			removed.push_back(column);
	}
	for(auto *column : removed)
	{
		// Reset rebuilds local declarations and MAM artifacts after updating the columns.
		for(auto *reference : column->getReferences())
		{
			auto *dependent = dynamic_cast<TableObject *>(reference);
			if(!dependent || dependent->getParentTable() != table || dependent->isAddedByRelationship())
				continue;
			auto *constraint = dynamic_cast<Constraint *>(dependent);
			if((constraint && constraint->getConstraintType() != ConstraintType::PrimaryKey) ||
					dynamic_cast<Index *>(dependent) || dynamic_cast<Trigger *>(dependent))
			{
				const auto name = dependent->getName();
				const bool fk = constraint && constraint->getConstraintType() == ConstraintType::ForeignKey;
				table->removeObject(dependent);
				const std::unique_ptr<TableObject> removed_dependency(dependent);
				if(fk)
					model.updateTableFKRelationships(table);
				report.add("Info", tr("Removed dependency %1.%2 for a removed column.").arg(table->getSignature(), name));
			}
		}
		const auto name = column->getName();
		table->removeObject(column);
		delete column;
		report.add("Info", tr("Removed column %1.%2.").arg(table->getSignature(), name));
	}
	for(auto *object : *projected->getObjectList(ObjectType::Column))
		if(auto *source = static_cast<Column *>(object); !table->getColumn(source->getName()))
		{
			auto column = std::make_unique<Column>();
			column->setName(source->getName());
			applyColumn(column.get(), source);
			table->addColumn(column.get());
			column.release();
			report.add("Info", tr("Added column %1.%2.").arg(table->getSignature(), source->getName()));
		}
	QStringList column_order;
	for(auto *column : *projected->getObjectList(ObjectType::Column))
		column_order.append(column->getName());
	if(Mdm::applyColumnOrder(table, column_order))
		report.add("Info", tr("Aligned column order for %1 with the projection.").arg(table->getSignature()));
}

void reconcileDeclarations(DatabaseModel &model, Table *table, const QJsonObject &entry, bool replace, Report &report)
{
	QSet<QString> wanted;
	for(const auto &value : entry["constraints"].toArray())
	{
		const auto spec = value.toObject();
		const auto name = spec["name"].toString();
		wanted.insert(name);
		auto *old = table->getConstraint(name);
		if(old && !replace)
			continue;
		auto constraint = std::make_unique<Constraint>();
		constraint->setName(name);
		if(spec["kind"] == "c")
		{
			constraint->setConstraintType(ConstraintType::Check);
			constraint->setExpression(spec["expression"].toString());
		}
		else if(spec["kind"] == "x")
		{
			const auto exclusion = spec["exclusion"].toObject();
			constraint->setConstraintType(ConstraintType::Exclude);
			constraint->setIndexType(IndexingType(exclusion["method"].toString()));
			constraint->setExpression(exclusion["predicate"].toString());
			constraint->setDeferrable(spec["deferred"].toBool());
			if(spec["initiallyDeferred"].toBool())
				constraint->setDeferralType(DeferralType::Deferred);
			std::vector<ExcludeElement> elements;
			for(const auto &value : exclusion["elements"].toArray())
			{
				const auto spec = value.toObject();
				auto left = PgSqlType::parseString(spec["left"].toString());
				auto right = PgSqlType::parseString(spec["right"].toString());
				const auto operator_name = spec["operator"].toString();
				auto *op = spec["operatorSchema"] == "pg_catalog" ? Mdm::systemOperator(&model, operator_name, left, right) :
					model.getOperator(spec["operatorSchema"].toString() + '.' + operator_name + '(' + *left + ',' + *right + ')');
				if(!op)
					fail(tr("Exclusion %1 requires operator %2.").arg(name, operator_name));
				ExcludeElement element;
				element.setOperator(op);
				auto *column = table->getColumn(spec["name"].toString());
				const auto definition = spec["definition"].toString();
				if(column && definition == BaseObject::formatName(column->getName()))
					element.setColumn(column);
				else
					element.setExpression(definition);
				elements.push_back(element);
			}
			constraint->addExcludeElements(elements);
		}
		else
		{
			constraint->setConstraintType(ConstraintType::Unique);
			constraint->setDeferrable(spec["deferred"].toBool());
			if(spec["initiallyDeferred"].toBool())
				constraint->setDeferralType(DeferralType::Deferred);
			constraint->setNullsNotDistinct(spec["nullsNotDistinct"].toBool());
			for(const auto &column : spec["columns"].toArray())
			{
				auto *key = table->getColumn(column.toString());
				if(!key)
					fail(tr("Constraint %1 references a column removed in the draft.").arg(name));
				constraint->addColumn(key, Constraint::SourceCols);
			}
		}
		if(old)
			table->removeObject(old);
		table->addConstraint(constraint.get());
		constraint.release();
	}
	if(replace)
	{
		std::vector<Constraint *> removed;
		for(auto *object : *table->getObjectList(ObjectType::Constraint))
			if(auto *constraint = static_cast<Constraint *>(object); !automatic(constraint) && !wanted.contains(constraint->getName()))
				removed.push_back(constraint);
		for(auto *constraint : removed)
			table->removeObject(constraint);
	}

	QSet<QString> projected_indexes;
	for(const auto &value : entry["indexes"].toArray())
	{
		const auto spec = value.toObject();
		const auto name = spec["name"].toString();
		projected_indexes.insert(name);
		if(auto *existing = table->getIndex(name); existing && !replace)
			continue;
		if(!spec["supported"].toBool())
		{
			report.add("Error", tr("Manual comparison is required for index %1.%2.").arg(table->getSignature(), name));
			continue;
		}
		auto index = std::make_unique<Index>();
		index->setName(name);
		index->setIndexingType(IndexingType(spec["method"].toString()));
		index->setIndexAttribute(Index::Unique, spec["unique"].toBool());
		index->setPredicate(spec["predicate"].toString());
		for(const auto &element : spec["elements"].toArray())
		{
			const auto info = element.toObject();
			const int options = info["options"].toInt();
			const auto element_name = info["name"].toString();
			const auto definition = info["definition"].toString();
			if(element_name.isEmpty() || definition != BaseObject::formatName(element_name))
				index->addIndexElement(definition, nullptr, nullptr, false, true, false);
			else if(auto *column = table->getColumn(element_name))
				index->addIndexElement(column, nullptr, nullptr, spec["method"] == "btree", !(options & 1), options & 2);
			else
				fail(tr("Index %1 references a column removed in the draft.").arg(name));
		}
		if(auto *old = table->getIndex(name))
			table->removeObject(old);
		table->addIndex(index.get());
		index.release();
	}
	if(replace)
	{
		std::vector<Index *> removed;
		for(auto *object : *table->getObjectList(ObjectType::Index))
			if(auto *index = static_cast<Index *>(object); index->getName().endsWith("_i") && !projected_indexes.contains(index->getName()))
				removed.push_back(index);
		for(auto *index : removed)
			table->removeObject(index);
	}
	QSet<QString> projected_triggers;
	for(const auto &value : entry["triggers"].toArray())
	{
		const auto spec = value.toObject();
		const auto name = spec["name"].toString();
		projected_triggers.insert(name);
		auto *previous = table->getTrigger(name);
		if(previous && !replace)
			continue;
		auto *function_schema = schemaFor(model, spec["functionSchema"].toString());
		const auto routine = spec["function"].toString();
		const auto signature = function_schema->getName(true) + '.' + BaseObject::formatName(routine) + "()";
		if(spec["constraint"].toBool() || spec["enabled"] != "O")
		{
			report.add("Error", tr("Trigger %1 on %2 needs manual comparison of its firing mode.").arg(name, table->getSignature()));
			continue;
		}
		auto *function = model.getFunction(signature);
		if(!function)
		{
			auto declaration = std::make_unique<Function>();
			declaration->setName(routine);
			declaration->setSchema(function_schema);
			declaration->setLanguage(model.getLanguage("plpgsql"));
			declaration->setReturnType(PgSqlType("trigger"));
			declaration->setFunctionSource("-- Definition managed by the owning migration track.");
			declaration->setSQLDisabled(true);
			model.addFunction(declaration.get());
			function = declaration.release();
		}
		auto trigger = std::make_unique<Trigger>();
		trigger->setName(name);
		trigger->setFunction(function);
		const auto flags = spec["flags"].toInt();
		trigger->setExecutePerRow(flags & 1);
		trigger->setFiringType(flags & 2 ? FiringType::Before : flags & 64 ? FiringType::InsteadOf : FiringType::After);
		trigger->setEvent(EventType::OnInsert, flags & 4);
		trigger->setEvent(EventType::OnDelete, flags & 8);
		trigger->setEvent(EventType::OnUpdate, flags & 16);
		trigger->setEvent(EventType::OnTruncate, flags & 32);
		trigger->setTransitionTableName(Trigger::OldTableName, spec["old"].toString());
		trigger->setTransitionTableName(Trigger::NewTableName, spec["new"].toString());
		if(spec["when"].toBool())
		{
			const auto definition = spec["definition"].toString();
			const auto begin = definition.indexOf(" WHEN (");
			const auto end = definition.lastIndexOf(") EXECUTE ");
			if(begin < 0 || end <= begin)
				fail(tr("Could not read the firing condition for %1.").arg(name));
			trigger->setCondition(definition.mid(begin + 7, end - begin - 7));
		}
		trigger->setParentTable(table);
		for(const auto &column : spec["columns"].toArray())
			if(auto *update = table->getColumn(column.toString()))
				trigger->addColumn(update);
			else
				fail(tr("Trigger %1 references a column removed in the draft.").arg(name));
		auto args = QByteArray::fromHex(spec["args"].toString().toLatin1()).split('\0');
		if(!args.isEmpty())
			args.removeLast();
		for(const auto &argument : args)
			trigger->addArgument(QString::fromUtf8(argument));
		if(previous)
			table->removeObject(previous);
		table->addTrigger(trigger.get());
		trigger.release();
	}
	if(replace)
	{
		std::vector<Trigger *> removed;
		for(auto *object : *table->getObjectList(ObjectType::Trigger))
			if(auto *trigger = static_cast<Trigger *>(object); !projected_triggers.contains(trigger->getName()) &&
			   !trigger->getName().endsWith("_audit_t"))
				removed.push_back(trigger);
		for(auto *trigger : removed)
			table->removeObject(trigger);
	}
}

bool domainInScope(const QString &schema, const QString &name, const ProjectionScope &scope)
{
	static const QRegularExpression platform_name("^st[A-Z][A-Za-z0-9]*$");
	return !Mdm::isStandardDomain(schema, name) &&
		   inScope(schema, platform_name.match(name).hasMatch() ? QStringLiteral("std") : name.section('_', 0, 0), scope);
}

QString domainTypeName(QString type)
{
	if(type.endsWith("[]"))
		type.chop(2);
	return type;
}

void reconcileDomains(DatabaseModel &model, const QJsonArray &objects, const QJsonArray &tables,
					  const ProjectionScope &scope, bool reset, bool remove, Mdm::ChangeRegister &reg, Report &report)
{
	QSet<QString> projected, needed, all_projected;
	for(const auto &item : objects)
	{
		const auto spec = item.toObject();
		all_projected.insert(qualified(spec));
		if(domainInScope(spec["schema"].toString(), spec["name"].toString(), scope))
		{
			projected.insert(qualified(spec));
			needed.insert(qualified(spec));
		}
	}
	if(remove)
	{
		QStringList actions;
		std::vector<Domain *> obsolete;
		for(auto *object : *model.getObjectList(ObjectType::Domain))
			if(auto *domain = static_cast<Domain *>(object); !domain->isSQLDisabled() &&
			   domainInScope(domain->getSchema()->getName(), domain->getName(), scope) &&
			   !projected.contains(domain->getSignature()) &&
			   (reset || reg.acceptProjectedDeclarationRemoval(ObjectType::Domain, domain->getSignature(), actions)))
				obsolete.push_back(domain);
		QHash<Domain *, QString> blocked;
		while(!obsolete.empty())
		{
			const auto previous = obsolete.size();
			obsolete.erase(std::remove_if(obsolete.begin(), obsolete.end(), [&](Domain *domain) {
				try
				{
					const auto name = domain->getSignature();
					model.removeObject(domain);
					reg.forgetProjectedDeclaration(domain);
					report.add("Info", tr("Removed domain %1.").arg(name));
					return true;
				}
				catch(Exception &error)
				{
					blocked.insert(domain, error.getErrorMessage());
					return false;
				}
			}), obsolete.end());
			if(obsolete.size() == previous)
			{
				for(auto *domain : obsolete)
					report.add("Error", blocked.value(domain));
				break;
			}
		}
		for(const auto &action : actions)
			report.add("Info", action);
		return;
	}

	for(auto *object : *model.getObjectList(ObjectType::Domain))
		if(object->isSQLDisabled() && !Mdm::isStandardDomain(object->getSchema()->getName(), object->getName()) &&
		   !all_projected.contains(object->getSignature()))
			report.add("Error", tr("External domain %1 is missing from the projection.").arg(object->getSignature()));

	for(const auto &item : tables)
	{
		const auto table = item.toObject();
		if(inScope(table["schema"].toString(), table["id"].toString(), scope))
			for(const auto &column : table["columns"].toArray())
				needed.insert(domainTypeName(column.toObject()["type"].toString()));
	}
	for(qsizetype idx = objects.size(); idx > 0; --idx)
	{
		const auto spec = objects.at(idx - 1).toObject();
		if(needed.contains(qualified(spec)) || model.getDomain(qualified(spec)))
			needed.insert(spec["base"].toString());
	}
	QStringList actions;
	for(const auto &item : objects)
	{
		const auto spec = item.toObject();
		const auto name = qualified(spec);
		auto *existing = model.getDomain(name);
		if(!existing && !needed.contains(name))
			continue;
		try
		{
			auto domain = std::make_unique<Domain>();
			domain->setName(spec["name"].toString());
			domain->setSchema(schemaFor(model, spec["schema"].toString()));
			domain->setType(PgSqlType::parseString(spec["base"].toString()));
			domain->setDefaultValue(spec["default"].toString());
			domain->setNotNull(spec["required"].toBool());
			if(!spec["collation"].isNull())
			{
				auto *collation = model.getCollation(spec["collation"].toString());
				if(!collation)
					fail(tr("Domain %1 requires its modeled collation.").arg(name));
				domain->setCollation(collation);
			}
			const auto checks = spec["checks"].toObject();
			for(auto it = checks.cbegin(); it != checks.cend(); ++it)
				domain->addCheckConstraint(it.key(), it.value().toString());
			const bool external = !projected.contains(name) || (existing && existing->isSQLDisabled());
			domain->setSQLDisabled(external);
			if(existing && Mdm::isStandardDomain(spec["schema"].toString(), spec["name"].toString()))
				continue; // MAM verifies its own domain definition after projection.
			if(existing && external)
			{
				if(!existing->getType().isExactTo(domain->getType()) ||
				   existing->getDefaultValue() != domain->getDefaultValue() ||
				   existing->isNotNull() != domain->isNotNull() || existing->getCollation() != domain->getCollation() ||
				   existing->getCheckConstraints() != domain->getCheckConstraints())
					report.add("Error", tr("External domain %1 differs from the projection.").arg(name));
			}
			else if(existing && reset)
			{
				existing->setType(domain->getType());
				existing->setDefaultValue(domain->getDefaultValue());
				existing->setNotNull(domain->isNotNull());
				existing->setCollation(domain->getCollation());
				existing->removeCheckConstraints();
				const auto checks = domain->getCheckConstraints();
				for(const auto &[check, expression] : checks)
					existing->addCheckConstraint(check, expression);
				existing->updateDependencies();
				existing->setCodeInvalidated(true);
			}
			else if(external || reset || reg.rebaseProjectedDeclaration(domain.get(), projected, actions))
			{
				model.addDomain(domain.get());
				if(!external)
					reg.acceptProjectedDeclaration(domain.get());
				domain.release();
				report.add("Info", tr("Added domain %1.").arg(name));
			}
		}
		catch(Exception &error)
		{
			report.add("Error", tr("%1: %2").arg(name, error.getErrorMessage()));
		}
		catch(const std::exception &error)
		{
			report.add("Error", tr("%1: %2").arg(name, QString::fromUtf8(error.what())));
		}
	}
	for(const auto &action : actions)
		report.add("Info", action);
}

void reconcileStandalone(DatabaseModel &model, const QJsonArray &objects, const ProjectionScope &scope, bool reset,
						 Mdm::ChangeRegister &reg, Report &report)
{
	QSet<QString> projected;
	for(const auto &value : objects)
	{
		const auto spec = value.toObject();
		if(inScope(spec["schema"].toString(), spec["name"].toString().section('_', 0, 0), scope))
			projected.insert(qualified(spec));
	}

	QStringList actions;
	if(!reset)
		for(const auto &entry : reg.entries(false))
		{
			const bool sequence = entry.kind.endsWith("-sequence");
			if((!sequence && !entry.kind.endsWith("-materialized-view")) || projected.contains(entry.object))
				continue;
			const auto schema_name = entry.object.section('.', 0, -2);
			auto *schema = model.getSchema(schema_name);
			const auto id = entry.object.section('.', -1).remove('"').section('_', 0, 0);
			if(schema && inScope(schema->getName(), id, scope))
				reg.acceptProjectedDeclarationRemoval(sequence ? ObjectType::Sequence : ObjectType::View, entry.object, actions);
		}

	for(const auto &value : objects)
	{
		const auto spec = value.toObject();
		const auto name = qualified(spec);
		if(!projected.contains(name))
			continue;
		try
		{
			auto *schema = schemaFor(model, spec["schema"].toString());
			if(spec["kind"] == "sequence")
			{
				if(!spec["owner"].isNull())
					fail(tr("Review the owned column of business sequence %1.").arg(name));
				auto sequence = std::make_unique<Sequence>();
				sequence->setName(spec["name"].toString());
				sequence->setSchema(schema);
				sequence->setValues(spec["min"].toString(), spec["max"].toString(), spec["increment"].toString(),
									spec["start"].toString(), spec["cache"].toString());
				sequence->setCycle(spec["cycle"].toBool());
				if(reset)
					if(auto *existing = model.getSequence(name))
					{
						existing->setValues(sequence->getMinValue(), sequence->getMaxValue(), sequence->getIncrement(),
											sequence->getStart(), sequence->getCache());
						existing->setCycle(sequence->isCycle());
						continue;
					}
				if(reset || reg.rebaseProjectedDeclaration(sequence.get(), projected, actions))
				{
					model.addSequence(sequence.get());
					reg.acceptProjectedDeclaration(sequence.release());
					report.add("Info", tr("Added business sequence %1.").arg(name));
				}
			}
			else
			{
				auto *existing = model.getView(name);
				if(existing && !existing->isMaterialized())
					fail(tr("A nonmaterialized view occupies the name %1.").arg(name));
				auto view = std::make_unique<View>();
				view->setName(spec["name"].toString());
				view->setSchema(schema);
				view->setMaterialized(true);
				auto definition = spec["definition"].toString().trimmed();
				if(definition.endsWith(';'))
					definition.chop(1);
				view->setSqlDefinition(definition);
				view->setWithNoData(!spec["populated"].toBool());
				if(!spec["tablespace"].isNull())
				{
					auto *tablespace = model.getTablespace(spec["tablespace"].toString());
					if(!tablespace)
						fail(tr("Materialized view %1 requires its modeled tablespace.").arg(name));
					view->setTablespace(tablespace);
				}
				if(reset && existing)
				{
					existing->setSqlDefinition(view->getSqlDefinition());
					existing->setWithNoData(view->isWithNoData());
					existing->setTablespace(view->getTablespace());
				}
				else if(reset || reg.rebaseProjectedDeclaration(view.get(), projected, actions))
				{
					model.addView(view.get());
					reg.acceptProjectedDeclaration(view.release());
					report.add("Info", tr("Added materialized view %1.").arg(name));
				}
			}
		}
		catch(Exception &error)
		{
			report.add("Error", error.getErrorMessage());
		}
		catch(const std::exception &error)
		{
			report.add("Error", QString::fromUtf8(error.what()));
		}
	}
	for(auto type : {ObjectType::Sequence, ObjectType::View})
	{
		std::vector<BaseObject *> removed;
		for(auto *object : *model.getObjectList(type))
		{
			const auto name = object->getName();
			const auto id = name.section('_', 0, 0);
			const bool declaration = type == ObjectType::View ? static_cast<View *>(object)->isMaterialized() :
				name.endsWith("_s") && name != id + "_s" && name != id + "_l_s";
			if(declaration && !Mdm::isExternal(object) && inScope(object->getSchema()->getName(), id, scope) &&
			   !projected.contains(object->getSignature()) &&
			   (reset || reg.acceptProjectedDeclarationRemoval(type, object->getSignature(), actions)))
				removed.push_back(object);
		}
		for(auto *object : removed)
			try
			{
				const auto name = object->getSignature();
				model.removeObject(object);
				reg.forgetProjectedDeclaration(object);
				report.add("Info", tr("Removed %1.").arg(name));
			}
			catch(Exception &error)
			{
				report.add("Error", error.getErrorMessage());
			}
	}
	for(const auto &action : actions)
		report.add("Info", action);
}

QStringList validatedModelRoots(QStringList roots)
{
	static const QRegularExpression root_pattern("^[a-z][a-z0-9]{2}$");
	for(auto &root : roots)
		root = root.trimmed();
	if(roots.isEmpty() || std::any_of(roots.cbegin(), roots.cend(), [&](const QString &root) {
		return !root_pattern.match(root).hasMatch();
	}))
		fail(tr("Specify root modules using three-character mnemonics."));
	roots.removeDuplicates();
	return roots;
}

void saveDbm(DatabaseModel &model, const QString &filename, bool replace_existing)
{
	const QFileInfo file(filename);
	if(!QDir().mkpath(file.absolutePath()))
		fail(tr("Could not create the model directory at %1.").arg(file.absolutePath()));
	QTemporaryDir directory(file.absolutePath() + "/.mdm-save-XXXXXX");
	if(!directory.isValid())
		fail(tr("Could not stage the model for saving."));

	const auto staged = directory.filePath(file.fileName());
	model.saveModel(staged, SchemaParser::XmlCode);
	if(!replace_existing)
	{
		// Moving a complete DBM into place preserves any file created by another process.
		QFile new_model(staged);
		if(!new_model.rename(file.absoluteFilePath()))
			fail(tr("Could not create the model at %1. %2").arg(filename, new_model.errorString()));
		return;
	}

	QFile input(staged);
	QSaveFile output(filename);
	if(!input.open(QIODevice::ReadOnly) || !output.open(QIODevice::WriteOnly))
		fail(tr("Could not save the synchronized model at %1.").arg(filename));
	const auto content = input.readAll();
	if(input.error() != QFileDevice::NoError || output.write(content) != content.size() || !output.commit())
		fail(tr("Could not save the synchronized model at %1.").arg(filename));
}

void createEmptyMdmModel(const QString &project, const QStringList &roots, const QString &output)
{
	if(project.trimmed().isEmpty() || output.isEmpty())
		fail(tr("Specify the project ID, Model roots and an output DBM file."));
	if(QFileInfo::exists(output))
		fail(tr("A file already exists at %1.").arg(output));

	const auto model_roots = validatedModelRoots(roots);
	DatabaseModel model;
	model.createSystemObjects(true);
	if(BaseObject::isValidName(project) && project.toUtf8().size() <= BaseObject::ObjectNameMaxLength)
		model.setName(project);
	const auto mnemonics = QJsonArray::fromStringList(model_roots);
	model.setMigrationProjection({{"project", project}, {"roots", mnemonics}, {"bootstrapRoots", mnemonics}});
	saveDbm(model, output, false);
}

void applyProjection(DatabaseModel &model, const Options &options, Report &report)
{
	const bool reset = options.operation == "reset";
	auto saved = model.getMigrationProjection();
	auto &reg = model.getChangeRegister();
	if(!reset)
		reg.enable(temporary_draft_name);
	reg.refresh();
	const auto original_register = reg.entries(true);
	auto scope = modelScope(model, !reset);
	auto requested = options.roots;
	if(requested.isEmpty() && scope.isEmpty() && options.allow_bootstrap && reset)
		for(const auto &value : saved["bootstrapRoots"].toArray())
			requested << value.toString();
	if(!requested.isEmpty())
		requested = validatedModelRoots(requested);
	if(scope.isEmpty() && requested.isEmpty())
		fail(tr("Add a local root namespace module (_m) before synchronizing the diagram."));

	const auto &config = options.connection;
	attribs_map connection_settings{
		{Connection::ParamServerFqdn, config["host"].toString()},
		{Connection::ParamPort, config["port"].toVariant().toString()},
		{Connection::ParamDbName, config["database"].toString()},
		{Connection::ParamUser, config["user"].toString()},
		{Connection::ParamSslMode, config["sslmode"].toString()},
		{Connection::ParamSslRootCert, config["sslrootcert"].toString()},
		{Connection::ParamConnTimeout, QStringLiteral("10")}
	};
	if(!config["password"].toString().isEmpty())
		connection_settings[Connection::ParamPassword] = config["password"].toString();
	Connection connection(connection_settings);
	if(config["database"].toString().isEmpty())
		fail(tr("Enter the Migration Projection database name."));
	connection.connect();
	connection.executeDDLCommand("BEGIN ISOLATION LEVEL REPEATABLE READ READ ONLY");
	const auto meta = query(connection, "SELECT metadata FROM public.__mdm_projection WHERE singleton").object();
	const auto project = meta["project"].toString();
	const auto diagram_project = saved["project"].toString(options.project);
	if(project.isEmpty() || diagram_project.isEmpty() || project != diagram_project)
		fail(tr("The projection project does not match the diagram project."));
	const auto baseline = saved["baseline"].toString();
	const auto target = meta["baseline"].toString();
	report.values["previousBaseline"] = baseline;
	report.values["targetBaseline"] = target;
	const auto tracks = meta["tracks"].toObject();
	const auto primary_track = meta["projectTrack"].toString();
	static const QRegularExpression level_pattern("^[0-9]{12}$");
	if(meta["revision"].toString().isEmpty() || !level_pattern.match(target).hasMatch() || tracks.size() < 2 ||
	   !tracks.contains("flyway_schema_history_mam") || !tracks.contains("flyway_schema_history") ||
	   tracks.value(primary_track).toString() != target)
		fail(tr("The projection migration metadata is incomplete."));
	if(!reset && !level_pattern.match(baseline).hasMatch())
		fail(tr("Update requires a verified diagram baseline. Use Reset to initialize a new model."));
	if(!reset && (!meta["latest"].toBool() || target.toULongLong() < baseline.toULongLong()))
		fail(tr("Update requires the latest migration at or above the diagram baseline."));
	static const QRegularExpression history_pattern("^flyway_schema_history(?:_[a-z0-9_]+)?$");
	QStringList empty_roots;
	for(auto track = tracks.begin(); track != tracks.end(); ++track)
	{
		if(!history_pattern.match(track.key()).hasMatch())
			fail(tr("Invalid Flyway history name in the projection."));
		if(!level_pattern.match(track.value().toString()).hasMatch())
			fail(tr("Invalid Flyway level for %1.").arg(track.key()));
		if(track.value().toString() == zero_level)
		{
			if(track.key() == "flyway_schema_history_mam" || track.key() == "flyway_schema_history")
				fail(tr("The platform and MAM histories must be installed."));
			QStringList roots;
			for(const auto &root : meta["zeroRoots"].toObject().value(track.key()).toArray())
				roots << root.toString();
			roots = validatedModelRoots(roots);
			const auto occupied = query(connection, QStringLiteral(R"(
WITH names AS (
 SELECT c.relname AS name FROM pg_class c WHERE c.relnamespace = 'public'::regnamespace
   AND c.relkind IN ('r','p','m','v','S','f')
 UNION ALL SELECT a.attname FROM pg_attribute a JOIN pg_class c ON c.oid = a.attrelid
   WHERE c.relnamespace = 'public'::regnamespace AND c.relkind IN ('r','p','m','v','S','f')
     AND a.attnum = 1 AND NOT a.attisdropped
 UNION ALL SELECT typname FROM pg_type WHERE typnamespace = 'public'::regnamespace
 UNION ALL SELECT proname FROM pg_proc WHERE pronamespace = 'public'::regnamespace
)
SELECT json_build_object('occupied', to_regclass('public.%1') IS NOT NULL OR
 EXISTS (SELECT FROM names WHERE name ~ '^(%2)([a-z][a-z0-9]{2})*_')))").arg(track.key(), roots.join('|'))).object();
			if(occupied["occupied"].toBool(true))
				fail(tr("Unexpected history or product objects at level zero for %1.").arg(track.key()));
			if(track.key() == primary_track)
				empty_roots = roots;
			continue;
		}
		const auto actual = query(connection, QStringLiteral(R"(
SELECT json_build_object('version', coalesce((SELECT version FROM public.%1
 WHERE success AND version IS NOT NULL ORDER BY installed_rank DESC LIMIT 1), ''),
 'failed', EXISTS (SELECT FROM public.%1 WHERE NOT success)))").arg(track.key())).object();
		if(actual["failed"].toBool() || actual["version"] != track.value())
			fail(tr("The Flyway history for %1 does not match the projection metadata.").arg(track.key()));
	}

	const auto tables = query(connection, catalog_query).array();
	const auto standalone = query(connection, standalone_query).array();
	const auto domains = query(connection, domains_query).array();
	connection.executeDDLCommand("ROLLBACK");
	QHash<QString, QJsonObject> catalog;
	QSet<QString> projected_roots;
	for(const auto &value : tables)
	{
		const auto entry = value.toObject();
		const auto name = qualified(entry);
		catalog.insert(name, entry);
		const auto id = entry["id"].toString();
		if(requested.contains(id) && entry["name"].toString().endsWith("_m") && !Mdm::isExternal(model.getTable(name)))
		{
			scope.insert({entry["schema"].toString(), id});
			projected_roots.insert(id);
		}
	}
	if(target == zero_level)
	{
		for(const auto &root : requested)
			scope.insert({QStringLiteral("public"), root});
		empty_roots.sort();
		if(rootMnemonics(scope) != empty_roots)
			fail(tr("The diagram roots do not match the empty project track."));
	}
	else
	{
		for(const auto &mnemonic : requested)
			if(!projected_roots.contains(mnemonic))
				fail(tr("The projection has no root namespace module (_m) with mnemonic %1.").arg(mnemonic));
	}
	report.values["roots"] = QJsonArray::fromStringList(rootMnemonics(scope));
	reconcileDomains(model, domains, tables, scope, reset, false, reg, report);
	if(!reset)
	{
		QSet<QString> projected_domains;
		for(const auto &domain : domains)
			projected_domains.insert(qualified(domain.toObject()));
		QHash<QString, QString> renamed_domains;
		for(const auto &entry : original_register)
			if(entry.active && entry.kind == "change-domain" && entry.before != entry.after &&
			   projected_domains.contains(entry.before) && !projected_domains.contains(entry.after) &&
			   model.getDomain(entry.after))
				renamed_domains.insert(entry.before, entry.after);
		if(!renamed_domains.isEmpty())
			for(auto it = catalog.begin(); it != catalog.end(); ++it)
			{
				auto columns = it.value()["columns"].toArray();
				for(qsizetype idx = 0; idx < columns.size(); ++idx)
				{
					auto column = columns.at(idx).toObject();
					const auto type = column["type"].toString();
					const auto domain = domainTypeName(type);
					if(renamed_domains.contains(domain))
					{
						column["type"] = renamed_domains.value(domain) + type.mid(domain.size());
						columns[idx] = column;
					}
				}
				it.value()["columns"] = columns;
			}
	}
	if(!reset)
		for(const auto &entry : original_register)
			if(entry.kind == "delete-table" && !catalog.contains(entry.table))
			{
				auto *schema = model.getSchema(entry.table.section('.', 0, -2));
				if(schema && inScope(schema->getName(), reg.deletedTableKeyName(entry.table), scope))
				{
					reg.acceptProjectedTableDeletion(entry.table);
					report.add("Info", tr("Resolved deletion of %1. The table is absent from the projection.").arg(entry.table));
				}
			}

	QHash<QString, Table *> existing;
	std::vector<Table *> removed;
	for(auto *object : *model.getObjectList(ObjectType::Table))
	{
		auto *table = static_cast<Table *>(object);
		const auto sig = table->getSignature();
		if(Mdm::isExternal(table))
		{
			const auto spec = catalog.value(sig);
			const auto fields = spec["columns"].toArray();
			const auto description = Mdm::describe(table);
			if(fields.isEmpty() || !description || spec["key"] != description->key->getName() ||
			   !description->key->getType().isExactTo(PgSqlType::parseString(fields.at(0).toObject()["type"].toString())))
				report.add("Error", tr("External table %1 does not match the projection key.").arg(sig));
			continue;
		}
		const auto description = Mdm::describe(table);
		auto *primary = table->getPrimaryKey();
		QString id;
		if(description)
			id = description->fullMnemonic();
		else if(Mdm::isLanguageExtension(table) && primary && primary->getColumnCount(Constraint::SourceCols) == 1)
			id = primary->getColumn(0, Constraint::SourceCols)->getName().chopped(3);
		if(!inScope(table->getSchema()->getName(), id, scope))
			continue;
		const auto original = reset ? sig : reg.originalTableName(table);
		if(!reset && original != sig && catalog.contains(original) && catalog.contains(sig))
		{
			const auto desired = catalog.value(original);
			if(auto *occupied = model.getTable(original); occupied && occupied != table)
				report.add("Error", tr("Could not restore the original name %1 because it is occupied.").arg(original));
			else
			{
				try
				{
					Mdm::applyProjectedModuleIdentity(&model, table, desired["name"].toString(), desired["id"].toString());
					report.add("Warning", tr("Canceled the rename of %1 to %2 because both exist in the projection.").arg(original, sig));
				}
				catch(Exception &error)
				{
					report.add("Error", error.getErrorMessage());
				}
				catch(const std::exception &error)
				{
					report.add("Error", QString::fromUtf8(error.what()));
				}
			}
		}
		const auto match = !reset && original != sig && !catalog.contains(original) && catalog.contains(sig) ? sig : original;
		if(!existing.contains(match) || original != sig)
			existing.insert(match, table);
		if(reset && !catalog.contains(match))
			removed.push_back(table);
		if(!reset && !catalog.contains(match))
		{
			if(reg.keepWhenRemoved(table))
				report.add("Warning", tr("Kept pending table %1 as a new declaration. Review its migration instructions.").arg(original));
			else
				removed.push_back(table);
		}
	}
	int stack = 0;
	for(const auto &value : tables)
	{
		const auto entry = catalog.value(qualified(value.toObject()));
		if(!inScope(entry["schema"].toString(), entry["id"].toString(), scope))
			continue;
		const auto name = qualified(entry);
		if(Mdm::isExternal(model.getTable(name)))
			continue;
		try
		{
			auto projected = makeTable(model, entry, stack);
			if(!reset)
			{
				const auto first = report.findings.size();
				reconcileDeclarations(model, projected.get(), entry, true, report);
				bool complete = true;
				for(auto index = first; index < report.findings.size(); ++index)
					if(report.findings.at(index).toObject()["severity"] == "Error")
						complete = false;
				if(!complete)
					continue;
			}
			if(!reset && reg.isDeletedInDraft(name))
			{
				QStringList changes, warnings;
				reg.rebaseColumns(nullptr, projected.get(), changes, &warnings);
				for(const auto &change : changes)
					report.add("Info", change);
				for(const auto &warning : warnings)
					report.add("Warning", warning);
				continue;
			}
			auto *table = existing.value(name);
			if(table)
			{
				const auto actual_key = table->getPrimaryKey()->getColumn(0, Constraint::SourceCols)->getName();
				if(!Mdm::isLanguageExtension(table) && actual_key != entry["key"].toString() &&
				   (reset || actual_key == reg.originalKeyName(table)))
				{
					Mdm::applyProjectedModuleIdentity(&model, table, entry["name"].toString(), entry["id"].toString());
					report.add("Info", tr("Updated %1 and its dependent names for key %2.").arg(name, entry["key"].toString()));
				}
				reconcileTable(model, table, projected.get(), reset, reg, report);
				if(reset)
					reconcileDeclarations(model, table, entry, true, report);
			}
			else
			{
				if(reset)
					reconcileDeclarations(model, projected.get(), entry, true, report);
				table = projected.get();
				model.addTable(table);
				projected.release();
				++stack;
				reg.acceptProjectedTable(table);
				report.add("Info", tr("Added %1 from the projection.").arg(name));
			}
		}
		catch(Exception &error)
		{
			report.add("Error", tr("%1: %2").arg(name, error.getErrorMessage()));
		}
		catch(const std::exception &error)
		{
			report.add("Error", tr("%1: %2").arg(name, QString::fromUtf8(error.what())));
		}
	}

	reconcileStandalone(model, standalone, scope, reset, reg, report);

	// Reconcile declarations first so references removed by the projection no longer block a drop.
	while(!removed.empty())
	{
		QHash<Table *, QString> blocked;
		const auto previous_count = removed.size();
		removed.erase(std::remove_if(removed.begin(), removed.end(), [&](Table *table) {
			const auto name = table->getSignature();
			const auto original = reg.originalTableName(table);
			try
			{
				model.removeTable(table);
				if(!reset)
					reg.acceptProjectedTableDeletion(original);
				report.add("Info", tr("Removed %1.").arg(name));
				return true;
			}
			catch(Exception &error)
			{
				blocked.insert(table, error.getErrorMessage());
				return false;
			}
		}), removed.end());
		if(removed.size() == previous_count)
		{
			for(auto *table : removed)
				report.add("Error", blocked.value(table));
			break;
		}
	}

	reconcileDomains(model, domains, tables, scope, reset, true, reg, report);
	const auto managed = Mdm::verify(&model);
	for(const auto &notice : managed.repairs)
		report.add("Info", notice);
	for(const auto &notice : managed.problems)
		report.add("Warning", notice);

	if(report.level == "Error" && !options.continue_on_error)
		return;
	if(reset)
		reg.clear();
	else
	{
		reg.refresh();
		const auto current_register = reg.entries(true);
		for(const auto &entry : original_register)
			if(entry.active && entry.kind != "instruction" && !entry.instruction.trimmed().isEmpty() &&
			   std::none_of(current_register.cbegin(), current_register.cend(), [&](const Mdm::MigrationEntry &current) {
				   return current.id == entry.id && current.active && current.kind == entry.kind;
			   }))
				report.add("Warning", tr("Review the retained migration instruction for %1 (%2).")
							   .arg(entry.object.isEmpty() ? entry.table : entry.table.isEmpty() ? entry.object : entry.table + '.' + entry.object,
									entry.kind));
	}
	report.values["applied"] = true;
	saved["project"] = project;
	saved["roots"] = target == zero_level ? report.values["roots"].toArray() :
		QJsonArray::fromStringList(rootMnemonics(modelScope(model, false)));
	saved["connection"] = report.values["connection"];
	saved["report"] = report.json();
	if(report.level != "Error")
	{
		saved.remove("bootstrapRoots");
		saved["baseline"] = target;
		saved["tracks"] = tracks;
		saved["revision"] = meta["revision"];
	}
	model.setMigrationProjection(saved);
}

Report runProjection(const Options &options)
{
	Report report(options);
	try
	{
		DatabaseModel model;
		model.createSystemObjects(false);
		model.loadModel(options.input);
		applyProjection(model, options, report);
		if(report.values["applied"].toBool() && !options.output.isEmpty())
			saveDbm(model, options.output, true);
	}
	catch(Exception &error)
	{
		report.values["applied"] = false;
		report.add("Error", error.getErrorMessage());
	}
	catch(const std::exception &error)
	{
		report.values["applied"] = false;
		report.add("Error", QString::fromUtf8(error.what()));
	}
	return report;
}
}

int Mdm::runProjectionBatch(const QStringList &arguments)
{
	QCommandLineParser parser;
	parser.setApplicationDescription(tr("Create an empty MDM model or synchronize a diagram against a verified Migration Projection."));
	parser.addOption({"create-mdm-model", tr("Create an empty DBM with --project, --roots and --output.")});
	parser.addHelpOption();
	for(const auto &key : {"migration-projection", "input", "output", "report", "connection-info", "project",
						   "host", "port", "database", "user", "sslmode", "sslrootcert"})
		parser.addOption({key, tr("Set %1.").arg(key), tr("value")});
	parser.addOption({"roots", tr("Specify comma-separated root module mnemonics to fetch from the projection."), tr("mnemonics")});
	parser.addOption({"continue-on-error", tr("Save changes that succeeded and retain the previous baseline.")});
	if(!parser.parse(arguments))
	{
		qCritical().noquote() << parser.errorText();
		return 2;
	}
	if(parser.isSet("help"))
	{
		qInfo().noquote() << parser.helpText();
		return 0;
	}
	Options options;
	options.operation = parser.value("migration-projection").toLower();
	options.input = parser.value("input");
	options.output = parser.value("output");
	options.project = parser.value("project");
	options.roots = parser.value("roots").split(',', Qt::SkipEmptyParts);
	options.continue_on_error = parser.isSet("continue-on-error");
	options.allow_bootstrap = true;
	const auto report_path = parser.value("report");
	try
	{
		if(parser.isSet("create-mdm-model"))
		{
			if(parser.isSet("migration-projection") || parser.isSet("input"))
				fail(tr("Model creation takes no input DBM or synchronization operation."));
			createEmptyMdmModel(options.project, options.roots, options.output);
			return 0;
		}

		if((options.operation != "reset" && options.operation != "update") || options.input.isEmpty() || report_path.isEmpty())
			fail(tr("Specify a Reset or Update operation, the input DBM file and a JSON report path."));
		if(QFileInfo(report_path).absoluteFilePath() == QFileInfo(options.input).absoluteFilePath() ||
		   (!options.output.isEmpty() && QFileInfo(report_path).absoluteFilePath() == QFileInfo(options.output).absoluteFilePath()))
			fail(tr("The JSON report must be written to a separate file."));
		Report report(options);
		try
		{
			if(parser.isSet("connection-info"))
				options.connection = readJson(parser.value("connection-info"));
			for(const auto &key : {"host", "port", "database", "user", "sslmode", "sslrootcert"})
				if(parser.isSet(key))
					options.connection[key] = parser.value(key);
			report = runProjection(options);
		}
		catch(const std::exception &error)
		{
			report.add("Error", QString::fromUtf8(error.what()));
		}
		writeJson(report_path, report.json());
		return report.level == "Error" ? 1 : 0;
	}
	catch(Exception &error)
	{
		qCritical().noquote() << error.getErrorMessage();
		return 2;
	}
	catch(const std::exception &error)
	{
		qCritical().noquote() << error.what();
		return 2;
	}
}

Mdm::StagedProjection Mdm::stageLiveProjection(ModelWidget *widget, const QString &operation,
											  const QString &connection_file, const QStringList &roots, const QString &workspace)
{
	const auto basename = projectionBasename(widget, operation);
	QDir dir(workspace);
	if(!dir.mkpath("input") || !dir.mkpath("output"))
		fail(tr("Could not create the Migration Projection workspace."));
	Options options{operation, {}, dir.filePath("input/" + basename), dir.filePath("output/" + basename),
					readJson(connection_file), roots, false};
	widget->saveModelCopy(options.input, true);
	const auto report = runProjection(options);
	return {report.values["applied"].toBool() ? options.output : QString(), report.json()};
}

QString Mdm::showProjectionDialog(ModelWidget *widget, const QString &workspace)
{
	const auto stored = widget->getDatabaseModel()->getMigrationProjection();
	const auto parameters = stored["connection"].toObject();
	const auto current_roots = rootMnemonics(modelScope(*widget->getDatabaseModel(), false));
	QDialog dialog(widget);
	dialog.setWindowTitle(tr("Migration Projection"));
	dialog.resize(690, 550);
	QVBoxLayout layout(&dialog);
	QFormLayout header;
	QLineEdit project(stored["project"].toString());
	QLabel roots(current_roots.isEmpty() ? tr("Add a local root namespace module (_m) before synchronizing.") : current_roots.join(", "));
	QLabel baseline(stored["baseline"].toString());
	header.addRow(tr("Project ID"), &project);
	header.addRow(tr("Baseline migration"), &baseline);
	header.addRow(tr("Root modules"), &roots);
	layout.addLayout(&header);
	QTabWidget tabs;
	QWidget connection_tab;
	QFormLayout fields(&connection_tab);
	QHash<QString,QLineEdit *> edits;
	for(const auto &key : {"host", "port", "database", "user", "sslmode", "sslrootcert", "password"})
	{
		auto *field = new QLineEdit(parameters[key].toVariant().toString(), &connection_tab);
		if(QString(key) == "password")
			field->setEchoMode(QLineEdit::Password);
		fields.addRow(key, field);
		edits.insert(key, field);
	}
	QPushButton load(tr("Load JSON connection file")), reset(tr("Reset")), update(tr("Update"));
	reset.setEnabled(!current_roots.isEmpty());
	update.setEnabled(!current_roots.isEmpty());
	fields.addRow(&load);
	fields.addRow(&reset, &update);
	tabs.addTab(&connection_tab, tr("Connection"));
	QPlainTextEdit report_view;
	report_view.setReadOnly(true);
	report_view.setPlainText(QJsonDocument(stored["report"].toObject()).toJson(QJsonDocument::Indented));
	tabs.addTab(&report_view, tr("Last report"));
	layout.addWidget(&tabs);
	QPushButton close(tr("Close"));
	layout.addWidget(&close);
	if(hasModelFileRole(widget->getFilename(), ModelFileRole::Current))
		reset.setDefault(true);
	else
		update.setDefault(true);
	QString applied;
	QObject::connect(&close, &QPushButton::clicked, &dialog, &QDialog::reject);
	QObject::connect(&load, &QPushButton::clicked, [&] {
		const auto filename = QFileDialog::getOpenFileName(&dialog, tr("Open connection information"), {}, tr("JSON files (*.json)"));
		if(filename.isEmpty())
			return;
		try
		{
			const auto values = readJson(filename);
			for(auto it = edits.begin(); it != edits.end(); ++it)
				it.value()->setText(values[it.key()].toVariant().toString());
		}
		catch(const std::exception &error)
		{
			QMessageBox::warning(&dialog, tr("Migration Projection"), QString::fromUtf8(error.what()));
		}
	});
	const auto execute = [&](const QString &operation) {
		const auto confirmation = operation == "reset" ?
			tr("Replace the project declarations with the projection and clear the change register?") :
			tr("Advance the model baseline and rebase its pending changes and instructions?");
		if(QMessageBox::question(&dialog, tr("Migration Projection"), confirmation) != QMessageBox::Yes)
			return;
		const auto basename = projectionBasename(widget, operation);
		QDir dir(workspace);
		dir.mkpath("input");
		dir.mkpath("output");
		Options options{operation, project.text(), dir.filePath("input/" + basename), dir.filePath("output/" + basename), {}, {}, false};
		for(auto it = edits.cbegin(); it != edits.cend(); ++it)
			options.connection[it.key()] = it.value()->text();
		try
		{
			widget->saveModelCopy(options.input);
		}
		catch(Exception &error)
		{
			QMessageBox::warning(&dialog, tr("Migration Projection"), error.getErrorMessage());
			return;
		}
		auto report = runProjection(options);
		if(report.level == "Error" && report.values.contains("targetBaseline") &&
		   QMessageBox::question(&dialog, tr("Migration Projection"),
			   tr("Some operations failed. Apply the remaining changes and keep the previous baseline?")) == QMessageBox::Yes)
		{
			options.continue_on_error = true;
			report = runProjection(options);
		}
		report_view.setPlainText(QJsonDocument(report.json()).toJson(QJsonDocument::Indented));
		tabs.setCurrentWidget(&report_view);
		if(report.values["applied"].toBool())
		{
			applied = options.output;
			dialog.accept();
		}
	};
	QObject::connect(&reset, &QPushButton::clicked, [&] { execute("reset"); });
	QObject::connect(&update, &QPushButton::clicked, [&] { execute("update"); });
	dialog.exec();
	return applied;
}
