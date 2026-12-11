/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDMCOLUMNFORM_H
#define MDMCOLUMNFORM_H

class DatabaseModel;
class OperationList;
class Table;
class QWidget;

namespace Mdm
{

enum class ColumnDialogResult { Cancelled, Created, Advanced };

bool canAddColumn(Table *table);
ColumnDialogResult createColumn(QWidget *parent, DatabaseModel *model, OperationList *operations, Table *table);

}

#endif
