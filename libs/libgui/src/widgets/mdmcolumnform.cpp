/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#include "mdmcolumnform.h"
#include "databasemodel.h"
#include "mdm.h"
#include "operationlist.h"
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <memory>

namespace
{

QString tr(const char *text)
{
	return QCoreApplication::translate("MdmColumnForm", text);
}

}

bool Mdm::canAddColumn(Table *table)
{
	return describe(table).has_value() && !isNamespace(table) && !table->isProtected();
}

Mdm::ColumnDialogResult Mdm::createColumn(QWidget *parent, DatabaseModel *model, OperationList *operations, Table *table)
{
	QDialog form(parent);
	form.setObjectName(QStringLiteral("mdm_column_form"));
	form.setWindowTitle(tr("New column"));
	QFormLayout layout(&form);
	QLineEdit name;
	name.setObjectName(QStringLiteral("mdm_column_name"));
	name.setMaxLength(BaseObject::ObjectNameMaxLength);
	QCheckBox optional(tr("Optional"));
	optional.setChecked(true);
	optional.setObjectName(QStringLiteral("mdm_column_optional"));
	QComboBox type;
	type.setObjectName(QStringLiteral("mdm_column_type"));
	type.addItems({"smallint", "integer", "bigint", "numeric", "boolean", "text", "varchar", "date", "time", "timestamptz", "uuid", "bytea"});
	type.setCurrentText(QStringLiteral("text"));
	QLabel error;
	error.setTextFormat(Qt::PlainText);
	error.setWordWrap(true);
	layout.addRow(tr("Name"), &name);
	layout.addRow(tr("Data type"), &type);
	layout.addRow(&optional);
	layout.addRow(&error);
	QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
	auto *advanced = buttons.addButton(tr("Advanced"), QDialogButtonBox::ActionRole);
	layout.addRow(&buttons);
	ColumnDialogResult result = ColumnDialogResult::Cancelled;
	QObject::connect(&buttons, &QDialogButtonBox::rejected, &form, &QDialog::reject);
	QObject::connect(advanced, &QPushButton::clicked, &form, [&]() {
		result = ColumnDialogResult::Advanced;
		form.accept();
	});
	QObject::connect(&buttons, &QDialogButtonBox::accepted, &form, [&]() {
		static const QRegularExpression convention(QStringLiteral("^[a-z][A-Za-z0-9]*$"));
		const auto column_name = name.text().trimmed();
		if(!canAddColumn(table) || model->isProtected())
		{
			error.setText(tr("The module is protected or unavailable."));
			return;
		}
		if(!convention.match(column_name).hasMatch())
		{
			error.setText(tr("Use camelCase without underscores for the column name."));
			return;
		}
		if(table->getColumn(column_name))
		{
			error.setText(tr("A column with this name already exists."));
			return;
		}
		auto column = std::make_unique<Column>();
		try
		{
			column->setName(column_name);
			column->setType(PgSqlType::parseString(type.currentText()));
			column->setNotNull(!optional.isChecked());
			table->addColumn(column.get());
			operations->registerObject(column.get(), Operation::ObjCreated, -1, table);
			column.release();
			table->setModified(true);
			result = ColumnDialogResult::Created;
			form.accept();
		}
		catch(Exception &failure)
		{
			if(column && column->getParentTable() == table && table->getColumn(column_name) == column.get())
				table->removeObject(column.get());
			error.setText(failure.getErrorMessage());
		}
	});
	name.setFocus();
	form.exec();
	return result;
}
