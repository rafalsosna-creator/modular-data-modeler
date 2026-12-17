/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDMCOLUMNFORM_H
#define MDMCOLUMNFORM_H

#include "pgsqltypes/pgsqltype.h"

class DatabaseModel;
class Column;
class OperationList;
class Table;
class QWidget;
class QString;

namespace Mdm
{

struct NewColumn
{
	QString name;
	PgSqlType type;
	bool mandatory = false;
	QString description;
	QString default_value;
};

QString prepareNewColumn(DatabaseModel *model, Table *table, NewColumn &definition);
QString addColumn(DatabaseModel *model, OperationList *operations, Table *table, NewColumn definition);

enum class ColumnDialogResult { Cancelled, Created, Advanced };
enum class ColumnField { Optionality, Name, Type };

bool canAddColumn(Table *table);
bool canEditColumn(Column *column);
ColumnDialogResult createColumn(QWidget *parent, DatabaseModel *model, OperationList *operations, Table *table);
QString setColumnMandatory(DatabaseModel *model, OperationList *operations, Column *column, bool mandatory);
bool editColumn(QWidget *parent, DatabaseModel *model, OperationList *operations, Column *column, ColumnField field);

}

#endif
