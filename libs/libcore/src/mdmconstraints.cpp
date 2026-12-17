/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#include "mdmconstraints.h"
#include "mdm.h"
#include "domain.h"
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

void collectColumnRefs(const QJsonValue &node, Table *table, QSet<Column *> &columns,
					   QHash<Column *, QList<int>> *locations = nullptr)
{
	if(node.isArray())
	{
		for(const auto &child : node.toArray())
			collectColumnRefs(child, table, columns, locations);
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
		{
			columns.insert(column);
			if(locations)
				(*locations)[column].append(reference.toObject().value("location").toInt(-1));
		}
		else if((count == 1 && name == table->getName()) || (count >= 2 && fields.last().toObject().contains("A_Star")))
			for(auto *column : *table->getObjectList(ObjectType::Column))
				columns.insert(static_cast<Column *>(column));
		return;
	}
	for(auto it = object.constBegin(); it != object.constEnd(); ++it)
		if(it.value().isArray() || it.value().isObject())
			collectColumnRefs(it.value(), table, columns, locations);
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
		const auto values = kind == "AEXPR_OP_ANY" ? right.toObject().value("A_ArrayExpr").toObject().value("elements").toArray() :
													right.toObject().value("List").toObject().value("items").toArray();
		if((kind == "AEXPR_IN" || kind == "AEXPR_OP_ANY") && operation == "=" && values.size() == 2 &&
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

QSet<Column *> Mdm::checkColumns(Table *table, const QString &expression, bool *parsed)
{
	const auto tree = parseExpression(expression);
	if(parsed)
		*parsed = !tree.isNull() && !tree.isUndefined();
	QSet<Column *> result;
	collectColumnRefs(tree, table, result);
	return result;
}

std::optional<QString> Mdm::rebindCheckColumn(Table *table, const QString &expression, Column *column, const QString &name)
{
	const auto tree = parseExpression(expression);
	if(tree.isNull() || tree.isUndefined())
		return std::nullopt;
	QSet<Column *> columns;
	QHash<Column *, QList<int>> locations;
	collectColumnRefs(tree, table, columns, &locations);
	auto matches = locations.value(column);
	std::sort(matches.begin(), matches.end(), std::greater<int>());
	auto sql = expression.toUtf8();
	static const QRegularExpression reference(QStringLiteral(
		R"(^(?:"(?:[^"]|"")*"|[\p{L}_][\p{L}\p{N}_$]*)(?:\s*\.\s*(?:"(?:[^"]|"")*"|[\p{L}_][\p{L}\p{N}_$]*))*)"));
	for(int offset : matches)
	{
		offset -= 8; // parseExpression prefixes the input with "SELECT (".
		if(offset < 0 || offset >= sql.size())
			return std::nullopt;
		const auto match = reference.match(QString::fromUtf8(sql.mid(offset)));
		if(!match.hasMatch())
			return std::nullopt;
		sql.replace(offset, match.captured().toUtf8().size(), BaseObject::formatName(name).toUtf8());
	}
	return QString::fromUtf8(sql);
}

bool Mdm::isTextCheckType(PgSqlType type)
{
	if(type.getDimension())
		return false;
	while(auto *domain = dynamic_cast<Domain *>(type.getObject()))
		type = domain->getType();
	return !type.getDimension() && type.isCharacterType();
}

std::vector<Mdm::ConstraintPreset> Mdm::fieldCheckPresets(PgSqlType type)
{
	using P = ConstraintPreset;
	if(type.getDimension())
		return {};
	while(auto *domain = dynamic_cast<Domain *>(type.getObject()))
		type = domain->getType();
	if(isTextCheckType(type))
		return {P::Nonblank, P::SingleLine, P::Email, P::WebUrl, P::HttpsUrl, P::Iban, P::Phone};
	if(!type.getDimension() && (type.isNumericType() || type.isIntegerType() || type.isFloatPointType()))
		return {P::Positive, P::Nonnegative, P::NumericRange};
	return {};
}

bool Mdm::isStandardMultiColumnCheck(Table *table, const QString &expression)
{
	return checkPreset(parseExpression(expression), table) != ConstraintPreset::Custom;
}

std::vector<Mdm::ConstraintPreset> Mdm::standardCheckPresets(const std::vector<Column *> &columns)
{
	using P = ConstraintPreset;
	if(columns.empty())
		return {};
	if(columns.size() == 1)
		return fieldCheckPresets(columns.front()->getType());
	std::vector<ConstraintPreset> presets {P::OptionalOne, P::RequiredOne, P::AllOrNone, P::AtLeastOne};
	if(columns.size() == 2)
	{
		const auto range = constraintRangeConstructor(columns[0]->getType());
		if((range == "daterange" || range == "tstzrange") && range == constraintRangeConstructor(columns[1]->getType()))
			presets.push_back(P::ValidPeriod);
	}
	return presets;
}

QString Mdm::fieldCheckLabel(ConstraintPreset preset)
{
	switch(preset)
	{
		case ConstraintPreset::OptionalOne: return "optionalOne";
		case ConstraintPreset::RequiredOne: return "requiredOne";
		case ConstraintPreset::AllOrNone: return "allOrNone";
		case ConstraintPreset::AtLeastOne: return "atLeastOne";
		case ConstraintPreset::ValidPeriod: return "validPeriod";
		case ConstraintPreset::Nonblank: return "nonBlank";
		case ConstraintPreset::SingleLine: return "singleLine";
		case ConstraintPreset::Email: return "email";
		case ConstraintPreset::WebUrl: return "webUrl";
		case ConstraintPreset::HttpsUrl: return "httpsUrl";
		case ConstraintPreset::Iban: return "iban";
		case ConstraintPreset::Phone: return "internationalPhone";
		case ConstraintPreset::Positive: return "positive";
		case ConstraintPreset::Nonnegative: return "nonnegative";
		case ConstraintPreset::NumericRange: return "numericRange";
		default: return {};
	}
}

QString Mdm::fieldCheckExpression(ConstraintPreset preset, const QString &value, const QString &lower, const QString &upper)
{
	static const auto whitespace = QStringLiteral(R"(U&'\0009\000A\000B\000C\000D\0020\0085\00A0\1680\2000\2001\2002\2003\2004\2005\2006\2007\2008\2009\200A\2028\2029\202F\205F\3000')");
	static const auto line_breaks = QStringLiteral(R"(U&'\000A\000B\000C\000D\0085\2028\2029')");
	switch(preset)
	{
		case ConstraintPreset::Nonblank:
			return QStringLiteral("length(btrim(%1::text, %2)) > 0").arg(value, whitespace);
		case ConstraintPreset::SingleLine:
			return QStringLiteral("(%1 AND length(translate(%2::text, %3, '')) = length(%2::text))")
				.arg(fieldCheckExpression(ConstraintPreset::Nonblank, value), value, line_breaks);
		case ConstraintPreset::Email: return value + QStringLiteral("::text ~ '^[^@[:space:]]+@[^@[:space:]]+$'");
		case ConstraintPreset::WebUrl: return value + QStringLiteral("::text ~* '^https?://[^/[:space:]?#]+[^[:space:]]*$'");
		case ConstraintPreset::HttpsUrl: return value + QStringLiteral("::text ~* '^https://[^/[:space:]?#]+[^[:space:]]*$'");
		case ConstraintPreset::Iban: return QStringLiteral("public.\"stdmam_ibanValid\"(%1::text)").arg(value);
		case ConstraintPreset::Phone: return value + QStringLiteral("::text COLLATE \"C\" ~ '^[+][1-9][0-9]{0,14}$'");
		case ConstraintPreset::Positive: return value + " > 0";
		case ConstraintPreset::Nonnegative: return value + " >= 0";
		case ConstraintPreset::NumericRange: return QStringLiteral("%1 BETWEEN %2 AND %3").arg(value, lower, upper);
		default: return {};
	}
}

const std::vector<Mdm::StandardDomain> &Mdm::standardDomains()
{
	const static QString single = QStringLiteral("public.\"stdmam_textValid\"(VALUE::text, true)");
	const static QString nonblank = QStringLiteral("public.\"stdmam_textValid\"(VALUE::text, false)");
	const static std::vector<StandardDomain> domains {
		{"st_name", "varchar(60)", "singleLine_ac", single},
		{"st_line", "varchar(500)", "singleLine_ac", single},
		{"st_description", "varchar(500)", "nonBlank_ac", nonblank},
		{"st_notes", "varchar(32000)", "nonBlank_ac", nonblank},
		{"st_amount", "numeric(19,2)", {}, {}},
		{"st_date", "date", {}, {}},
		{"st_datetime", "timestamp(0)", {}, {}},
		{"st_dateminute", "timestamp(0)", "minutePrecision_ac",
		 "VALUE = date_trunc('minute', VALUE)"},
		{"stIban", "varchar(34)", "stIban_check", QStringLiteral("public.\"stdmam_ibanValid\"(VALUE)")},
		{"stCountryCode", "varchar(2)", "stCountryCode_check", "VALUE COLLATE \"C\" ~ '^[A-Z]{2}$'"},
		{"stCurrencyCode", "varchar(3)", "stCurrencyCode_check", "VALUE COLLATE \"C\" ~ '^[A-Z]{3}$'"}
	};
	return domains;
}

bool Mdm::isStandardDomain(const QString &schema, const QString &name)
{
	const auto &domains = standardDomains();
	return schema == "public" && std::any_of(domains.cbegin(), domains.cend(), [&name](const auto &domain) {
		return domain.name == name;
	});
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
		case ConstraintPreset::Nonblank: return QCoreApplication::translate("MdmConstraintForm", "Nonblank text");
		case ConstraintPreset::SingleLine: return QCoreApplication::translate("MdmConstraintForm", "Nonblank single-line text");
		case ConstraintPreset::Email: return QCoreApplication::translate("MdmConstraintForm", "Email address");
		case ConstraintPreset::WebUrl: return QCoreApplication::translate("MdmConstraintForm", "Web URL");
		case ConstraintPreset::HttpsUrl: return QCoreApplication::translate("MdmConstraintForm", "HTTPS URL");
		case ConstraintPreset::Iban: return QStringLiteral("IBAN");
		case ConstraintPreset::Phone: return QCoreApplication::translate("MdmConstraintForm", "International phone number");
		case ConstraintPreset::Positive: return QCoreApplication::translate("MdmConstraintForm", "Positive number");
		case ConstraintPreset::Nonnegative: return QCoreApplication::translate("MdmConstraintForm", "Nonnegative number");
		case ConstraintPreset::NumericRange: return QCoreApplication::translate("MdmConstraintForm", "Numeric range");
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
		const auto name = constraint->getName();
		auto kind = name.section('_', -1).toUpper();
		if(!QStringList{"C", "SC", "AC", "U", "AU", "E", "AE"}.contains(kind))
			kind = (~type).left(1).toUpper();
		result.push_back({constraint, std::move(columns), name, kind, preset});
	}
	std::sort(result.begin(), result.end(), [](const auto &first, const auto &second) {
		return first.constraint->getName() < second.constraint->getName();
	});
	return result;
}
