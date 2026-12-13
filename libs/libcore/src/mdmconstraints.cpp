/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#include "mdmconstraints.h"
#include "mdm.h"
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

void addExpressionColumns(const QString &expression, Table *table, QSet<Column *> &columns)
{
	if(expression.isEmpty())
		return;
	// The newline keeps a trailing SQL line comment inside the parentheses.
	const auto query = (QStringLiteral("SELECT (") + expression + QStringLiteral("\n)")).toUtf8();
	const auto parsed = pg_query_parse(query.constData());
	if(!parsed.error && parsed.parse_tree)
	{
		const auto statements = QJsonDocument::fromJson(parsed.parse_tree).object().value("stmts").toArray();
		if(statements.size() == 1)
		{
			const auto select = statements.first().toObject().value("stmt").toObject().value("SelectStmt").toObject();
			const auto targets = select.value("targetList").toArray();
			if(targets.size() == 1)
				collectColumnRefs(targets.first().toObject().value("ResTarget").toObject().value("val"), table, columns);
		}
	}
	pg_query_free_parse_result(parsed);
}

}

bool Mdm::isDiagramConstraint(Constraint *constraint)
{
	return constraint && (constraint->getConstraintType() == ConstraintType::Check ||
			constraint->getConstraintType() == ConstraintType::Exclude);
}

std::vector<Mdm::DiagramConstraint> Mdm::diagramConstraints(Table *table)
{
	std::vector<DiagramConstraint> result;
	if(!describe(table))
		return result;
	for(auto *object : *table->getObjectList(ObjectType::Constraint))
	{
		auto *constraint = static_cast<Constraint *>(object);
		if(!isDiagramConstraint(constraint))
			continue;
		QSet<Column *> columns;
		addExpressionColumns(constraint->getExpression(), table, columns);
		if(constraint->getConstraintType() == ConstraintType::Exclude)
		{
			for(auto &element : constraint->getExcludeElements())
			{
				if(auto *column = element.getColumn())
					columns.insert(column);
				else
					addExpressionColumns(element.getExpression(), table, columns);
			}
		}
		result.push_back({constraint, std::move(columns)});
	}
	std::sort(result.begin(), result.end(), [](const auto &first, const auto &second) {
		return first.constraint->getName() < second.constraint->getName();
	});
	return result;
}
