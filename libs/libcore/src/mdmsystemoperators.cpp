/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#include "mdmsystemoperators.h"
#include "databasemodel.h"
#include "defaultlanguages.h"
#include <algorithm>
#include <memory>
#include <set>

namespace
{
QString operatorSignature(const QString &name, PgSqlType left, PgSqlType right)
{
	return QStringLiteral("pg_catalog.%1(%2,%3)").arg(name, left.getTypeName(true), right.getTypeName(true));
}

void ensureOperator(DatabaseModel *model, Schema *schema, Language *internal, const QString &name,
					PgSqlType left, PgSqlType right, const QString &procedure)
{
	const auto signature = operatorSignature(name, left, right);
	if(auto *existing = model->getOperator(signature))
	{
		auto *function = existing->getFunction(Operator::FuncOperator);
		if(existing->isSQLDisabled() && function && function->isSQLDisabled() && function->getSchema() == schema &&
				function->getName() == procedure)
		{
			function->setSystemObject(true);
			existing->setSystemObject(true);
		}
		return;
	}

	auto function = std::make_unique<Function>();
	function->setName(procedure);
	function->setSchema(schema);
	function->setLanguage(internal);
	function->setReturnType(PgSqlType("boolean"));
	function->addParameter(Parameter("lhs", left));
	function->addParameter(Parameter("rhs", right));
	function->setFunctionSource(procedure);
	auto *procedure_object = model->getFunction(function->getSignature());
	if(!procedure_object)
	{
		function->setSystemObject(true);
		model->addFunction(function.get());
		procedure_object = function.release();
	}
	else if(procedure_object->isSQLDisabled())
		procedure_object->setSystemObject(true);
	auto op = std::make_unique<Operator>();
	op->setName(name);
	op->setSchema(schema);
	op->setArgumentType(left, Operator::LeftArg);
	op->setArgumentType(right, Operator::RightArg);
	op->setFunction(procedure_object, Operator::FuncOperator);
	op->setSystemObject(true);
	model->addOperator(op.get());
	op.release();
}
}

Operator *Mdm::systemOperator(DatabaseModel *model, const QString &name, PgSqlType left, PgSqlType right)
{
	if(auto *exact = model->getOperator(operatorSignature(name, left, right)))
		return exact;
	const auto canonical = [](PgSqlType type) {
		if(type.getDimension())
			return type;
		if(type.isSerialType())
			return type.getAliasType();
		const auto alias = type.getTypeName(false);
		if(alias == "varchar" || alias == "character varying") return PgSqlType("text");
		if(alias == "int2") return PgSqlType("smallint");
		if(alias == "int4") return PgSqlType("integer");
		if(alias == "int8") return PgSqlType("bigint");
		if(alias == "decimal") return PgSqlType("numeric");
		if(alias == "bool") return PgSqlType("boolean");
		return type;
	};
	return model->getOperator(operatorSignature(name, canonical(left), canonical(right)));
}

void Mdm::ensureSystemOperators(DatabaseModel *model)
{
	auto *schema = model->getSchema("pg_catalog");
	auto *internal = dynamic_cast<Language *>(model->getObject(DefaultLanguages::Internal, ObjectType::Language));
	if(!schema || !internal)
		return;
	const QStringList comparison {"=", "<>", "<", ">", "<=", ">="};
	const QStringList suffixes {"eq", "ne", "lt", "gt", "le", "ge"};
	const struct { const char *type; const char *prefix; } types[] = {
		{"smallint", "int2"}, {"integer", "int4"}, {"bigint", "int8"}, {"numeric", "numeric_"},
		{"boolean", "bool"}, {"text", "text_"}, {"date", "date_"}, {"time", "time_"},
		{"timestamptz", "timestamptz_"}, {"timestamp", "timestamp_"}, {"uuid", "uuid_"}, {"bytea", "bytea"},
		{"anyrange", "range_"}, {"anymultirange", "multirange_"}
	};
	for(const auto &[type, prefix] : types)
		for(int idx = 0; idx < comparison.size(); ++idx)
		{
			const auto procedure = QString::fromLatin1(prefix) + suffixes[idx];
			ensureOperator(model, schema, internal, comparison[idx], PgSqlType(type), PgSqlType(type),
						   procedure == "text_eq" ? QStringLiteral("texteq") : procedure == "text_ne" ? QStringLiteral("textne") : procedure);
		}
	const struct { const char *name; const char *left; const char *right; const char *procedure; } ranges[] = {
		{"&&", "anyrange", "anyrange", "range_overlaps"},
		{"@>", "anyrange", "anyrange", "range_contains"},
		{"<@", "anyrange", "anyrange", "range_contained_by"},
		{"-|-", "anyrange", "anyrange", "range_adjacent"},
		{"@>", "anyrange", "anyelement", "range_contains_elem"},
		{"<@", "anyelement", "anyrange", "elem_contained_by_range"},
		{"&&", "anymultirange", "anymultirange", "multirange_overlaps_multirange"},
		{"@>", "anymultirange", "anymultirange", "multirange_contains_multirange"},
		{"<@", "anymultirange", "anymultirange", "multirange_contained_by_multirange"},
		{"-|-", "anymultirange", "anymultirange", "multirange_adjacent_multirange"},
		{"@>", "anymultirange", "anyelement", "multirange_contains_elem"},
		{"<@", "anyelement", "anymultirange", "elem_contained_by_multirange"},
		{"&&", "anyrange", "anymultirange", "range_overlaps_multirange"},
		{"@>", "anyrange", "anymultirange", "range_contains_multirange"},
		{"<@", "anyrange", "anymultirange", "range_contained_by_multirange"},
		{"-|-", "anyrange", "anymultirange", "range_adjacent_multirange"},
		{"&&", "anymultirange", "anyrange", "multirange_overlaps_range"},
		{"@>", "anymultirange", "anyrange", "multirange_contains_range"},
		{"<@", "anymultirange", "anyrange", "multirange_contained_by_range"},
		{"-|-", "anymultirange", "anyrange", "multirange_adjacent_range"}
	};
	for(const auto &[name, left, right, procedure] : ranges)
		ensureOperator(model, schema, internal, name, PgSqlType(left), PgSqlType(right), procedure);
}

QString Mdm::referencedSystemOperatorXml(DatabaseModel *model)
{
	QString functions, operators;
	std::set<Function *> emitted;
	for(auto *object : *model->getObjectList(ObjectType::Operator))
	{
		auto *op = static_cast<Operator *>(object);
		if(!op->isSystemObject())
			continue;
		const auto refs = op->getReferences();
		if(std::none_of(refs.begin(), refs.end(), [](BaseObject *ref) { return !ref->isSystemObject(); }))
			continue;
		// Upstream pgModeler needs a native definition for both references. They are SQL-disabled.
		auto *function = op->getFunction(Operator::FuncOperator);
		if(function && function->isSystemObject() && emitted.insert(function).second)
			functions += function->getSourceCode(SchemaParser::XmlCode);
		operators += op->getSourceCode(SchemaParser::XmlCode);
	}
	return functions + operators;
}
