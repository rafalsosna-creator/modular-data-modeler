/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#include "mdmconstraints.h"
#include "mdm.h"
#include "operator.h"
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>

extern "C" {
#include "pg_query.h"
}

namespace
{

QString identifier(const QJsonValue &value)
{
	return value.toObject().value("String").toObject().value("sval").toString();
}

void collectColumnRefs(const QJsonValue &node, Table *table, QSet<Column *> &columns)
{
	if(node.isArray())
	{
		for(const auto &child : node.toArray())
			collectColumnRefs(child, table, columns);
		return;
	}
	const auto object = node.toObject();
	const auto reference = object.value("ColumnRef");
	if(reference.isObject())
	{
		const auto fields = reference.toObject().value("fields").toArray();
		const auto count = fields.size();
		auto *schema = table->getSchema();
		if(count < 1 || count > 4 || (count >= 2 && identifier(fields.at(count - 2)) != table->getName()) ||
				(count >= 3 && (!schema || identifier(fields.at(count - 3)) != schema->getName())) ||
				(count == 4 && (!table->getDatabase() || identifier(fields.first()) != table->getDatabase()->getName())))
			return;
		const auto name = identifier(fields.last());
		if(auto *column = name.isEmpty() ? nullptr : table->getColumn(name))
			columns.insert(column);
		else if((count == 1 && name == table->getName()) || (count >= 2 && fields.last().toObject().contains("A_Star")))
			for(auto *column : *table->getObjectList(ObjectType::Column))
				columns.insert(static_cast<Column *>(column));
		return;
	}
	for(auto it = object.constBegin(); it != object.constEnd(); ++it)
		if(it.value().isArray() || it.value().isObject())
			collectColumnRefs(it.value(), table, columns);
}

QJsonValue parseExpression(const QString &expression)
{
	if(expression.isEmpty())
		return {};
	// The newline keeps a trailing SQL line comment inside the parentheses.
	const auto query = (QStringLiteral("SELECT (") + expression + QStringLiteral("\n)")).toUtf8();
	const auto parsed = pg_query_parse(query.constData());
	QJsonValue result;
	if(!parsed.error && parsed.parse_tree)
	{
		const auto statements = QJsonDocument::fromJson(parsed.parse_tree).object().value("stmts").toArray();
		if(statements.size() == 1)
		{
			const auto select = statements.first().toObject().value("stmt").toObject().value("SelectStmt").toObject();
			const auto targets = select.value("targetList").toArray();
			if(targets.size() == 1)
				result = targets.first().toObject().value("ResTarget").toObject().value("val");
		}
	}
	pg_query_free_parse_result(parsed);
	return result;
}

Column *simpleColumn(const QJsonValue &node, Table *table)
{
	const auto fields = node.toObject().value("ColumnRef").toObject().value("fields").toArray();
	if(fields.isEmpty() || !table->getColumn(identifier(fields.last())))
		return nullptr;
	QSet<Column *> columns;
	collectColumnRefs(node, table, columns);
	return columns.size() == 1 ? *columns.cbegin() : nullptr;
}

QString simpleCall(const QJsonValue &node, QJsonArray &args)
{
	const auto call = node.toObject().value("FuncCall").toObject();
	const auto names = call.value("funcname").toArray();
	if((names.size() != 1 && (names.size() != 2 || identifier(names.first()) != "pg_catalog")) ||
			call.contains("over") || call.contains("agg_filter") || call.contains("agg_order") ||
			call.value("agg_star").toBool() || call.value("agg_distinct").toBool() ||
			call.value("agg_within_group").toBool() || call.value("func_variadic").toBool())
		return {};
	args = call.value("args").toArray();
	return identifier(names.last());
}

bool integerIs(const QJsonValue &node, int value)
{
	const auto integer = node.toObject().value("A_Const").toObject().value("ival");
	return integer.isObject() && integer.toObject().value("ival").toInt() == value;
}

Mdm::ConstraintPreset checkPreset(const QJsonValue &definition, Table *table)
{
	using Preset = Mdm::ConstraintPreset;
	const auto expression = definition.toObject().value("A_Expr").toObject();
	const auto operators = expression.value("name").toArray();
	if(operators.size() != 1)
		return Preset::Custom;
	const auto operation = identifier(operators.first());
	const auto kind = expression.value("kind").toString();
	const auto left = expression.value("lexpr"), right = expression.value("rexpr");
	QJsonArray args;
	if(simpleCall(left, args) == "num_nonnulls" && !args.isEmpty() &&
			std::all_of(args.cbegin(), args.cend(), [table](const auto &arg) { return simpleColumn(arg, table); }))
	{
		if((kind.isEmpty() || kind == "AEXPR_OP") && integerIs(right, 1))
		{
			if(operation == "<=") return Preset::OptionalOne;
			if(operation == "=") return Preset::RequiredOne;
			if(operation == ">=") return Preset::AtLeastOne;
		}
		const auto values = right.toObject().value("List").toObject().value("items").toArray();
		if(kind == "AEXPR_IN" && operation == "=" && values.size() == 2 &&
				integerIs(values.first(), 0) && integerIs(values.last(), args.size()))
			return Preset::AllOrNone;
	}
	if((kind.isEmpty() || kind == "AEXPR_OP") && operation == ">=")
	{
		auto *upper = simpleColumn(left, table), *lower = simpleColumn(right, table);
		if(upper && lower && upper != lower)
		{
			const auto range = Mdm::constraintRangeConstructor(lower->getType());
			if((range == "daterange" || range == "tstzrange") && range == Mdm::constraintRangeConstructor(upper->getType()))
				return Preset::ValidPeriod;
		}
	}
	return Preset::Custom;
}

bool usesSystemOperator(ExcludeElement &element, const QString &name)
{
	auto *op = element.getOperator();
	return op && op->getName(false, false) == name && op->getSchema() && op->getSchema()->getName() == "pg_catalog";
}

bool matchesNoOverlap(std::vector<ExcludeElement> &elements, const QJsonValue &definition, Table *table)
{
	if(elements.empty() || !usesSystemOperator(elements.back(), "&&") || elements.back().getColumn() ||
			!std::all_of(elements.begin(), elements.end() - 1, [](auto &element) {
				return element.getColumn() && usesSystemOperator(element, "=");
			}))
		return false;
	QJsonArray args;
	const auto constructor = simpleCall(definition, args);
	if(constructor.isEmpty() || args.size() != 3)
		return false;
	const auto bounds = args.last().toObject().value("A_Const").toObject().value("sval").toObject().value("sval").toString();
	if(bounds != "[)" && (bounds != "[]" || constructor != "daterange"))
		return false;
	auto *lower = simpleColumn(args.at(0), table), *upper = simpleColumn(args.at(1), table);
	return lower && upper && lower != upper && lower->getType().isEquivalentTo(upper->getType()) &&
			Mdm::constraintRangeConstructor(lower->getType()) == constructor &&
			Mdm::constraintRangeConstructor(upper->getType()) == constructor;
}

}

bool Mdm::isDiagramConstraint(Constraint *constraint)
{
	return constraint && (constraint->getConstraintType() == ConstraintType::Check ||
			constraint->getConstraintType() == ConstraintType::Exclude || constraint->getConstraintType() == ConstraintType::Unique);
}

QString Mdm::constraintPresetLabel(ConstraintPreset preset)
{
	switch(preset)
	{
		case ConstraintPreset::OptionalOne: return QCoreApplication::translate("MdmConstraintForm", "One of (optional)");
		case ConstraintPreset::RequiredOne: return QCoreApplication::translate("MdmConstraintForm", "One of (mandatory)");
		case ConstraintPreset::AllOrNone: return QCoreApplication::translate("MdmConstraintForm", "All or none");
		case ConstraintPreset::AtLeastOne: return QCoreApplication::translate("MdmConstraintForm", "At least one");
		case ConstraintPreset::ValidPeriod: return QCoreApplication::translate("MdmConstraintForm", "Valid period");
		case ConstraintPreset::NoOverlap: return QCoreApplication::translate("MdmConstraintForm", "No overlap");
		default: return {};
	}
}

QString Mdm::constraintRangeConstructor(PgSqlType type)
{
	if(type.getDimension())
		return {};
	if(type == "date") return QStringLiteral("daterange");
	if(type == "timestamptz" || (type == "timestamp" && type.isWithTimezone())) return QStringLiteral("tstzrange");
	if(type == "timestamp") return QStringLiteral("tsrange");
	if(type == "numeric") return QStringLiteral("numrange");
	if(type == "integer" || type == "smallint") return QStringLiteral("int4range");
	if(type == "bigint") return QStringLiteral("int8range");
	return {};
}

Constraint *Mdm::standardDictionaryUnique(Table *table, const QString &column_name)
{
	const auto module = describe(table);
	if(!module || !table->getName().endsWith("_d") || (column_name != "name" && column_name != "ordinal"))
		return nullptr;
	auto *key = table->getConstraint(module->fullMnemonic() + '_' + column_name + "_au");
	return key && key->getConstraintType() == ConstraintType::Unique && key->getColumnCount(Constraint::SourceCols) == 1 &&
			key->getColumn(0, Constraint::SourceCols) == table->getColumn(column_name) ? key : nullptr;
}

QString Mdm::effectivityConstraintName(Table *table)
{
	const auto module = describe(table);
	return module ? module->fullMnemonic() + QStringLiteral("_noOverlap_ae") : QString();
}

Constraint *Mdm::standardEffectivityConstraint(Table *table)
{
	const auto name = effectivityConstraintName(table);
	auto *key = name.isEmpty() ? nullptr : table->getConstraint(name);
	if(!key && !name.isEmpty())
		key = table->getConstraint(name.chopped(QStringLiteral("_noOverlap_ae").size()) + QStringLiteral("_effectivnes_e"));
	if(!key || key->getConstraintType() != ConstraintType::Exclude || key->getIndexType() != IndexingType::Gist ||
			!key->getExpression().trimmed().isEmpty())
		return nullptr;
	auto elements = key->getExcludeElements();
	if(elements.empty())
		return nullptr;
	const auto definition = parseExpression(elements.back().getExpression());
	if(!matchesNoOverlap(elements, definition, table))
		return nullptr;
	QJsonArray args;
	const auto constructor = simpleCall(definition, args);
	const auto suffix = constructor == "daterange" ? QStringLiteral("Date") : QStringLiteral("Dati");
	return (constructor == "daterange" || constructor == "tstzrange") &&
			simpleColumn(args.at(0), table)->getName() == "effective" + suffix &&
			simpleColumn(args.at(1), table)->getName() == "expiry" + suffix ? key : nullptr;
}

std::vector<Mdm::DiagramConstraint> Mdm::diagramConstraints(Table *table)
{
	std::vector<DiagramConstraint> result;
	const auto module = describe(table);
	if(!module)
		return result;
	const auto prefix = module->fullMnemonic() + '_';
	for(auto *object : *table->getObjectList(ObjectType::Constraint))
	{
		auto *constraint = static_cast<Constraint *>(object);
		if(!isDiagramConstraint(constraint))
			continue;
		QSet<Column *> columns;
		auto type = constraint->getConstraintType();
		const auto expression = parseExpression(constraint->getExpression());
		collectColumnRefs(expression, table, columns);
		auto preset = ConstraintPreset::Custom;
		if(type == ConstraintType::Unique)
		{
			const auto key_columns = constraint->getColumns(Constraint::SourceCols);
			columns = QSet<Column *>(key_columns.begin(), key_columns.end());
		}
		else if(type == ConstraintType::Check)
			preset = checkPreset(expression, table);
		else if(type == ConstraintType::Exclude)
		{
			auto elements = constraint->getExcludeElements();
			QJsonValue element_expression;
			for(auto &element : elements)
			{
				if(auto *column = element.getColumn())
					columns.insert(column);
				else
				{
					element_expression = parseExpression(element.getExpression());
					collectColumnRefs(element_expression, table, columns);
				}
			}
			if(constraint->getIndexType() == IndexingType::Gist && constraint->getExpression().trimmed().isEmpty() &&
					matchesNoOverlap(elements, element_expression, table))
				preset = ConstraintPreset::NoOverlap;
		}
		const auto kind = (~type).left(1).toUpper();
		auto name = constraint->getName();
		if(name.startsWith(prefix) && name.endsWith('_' + kind.toLower()) && name.size() > prefix.size() + 2)
			name = name.mid(prefix.size(), name.size() - prefix.size() - 2);
		result.push_back({constraint, std::move(columns), name, kind, preset});
	}
	std::sort(result.begin(), result.end(), [](const auto &first, const auto &second) {
		return first.constraint->getName() < second.constraint->getName();
	});
	return result;
}
