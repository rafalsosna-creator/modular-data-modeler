/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#include "mdmchangeregisterdialog.h"
#include "mdmchangeregister.h"
#include "modelwidget.h"
#include <QCheckBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QInputDialog>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace
{
QString tr(const char *text)
{
	return QCoreApplication::translate("MdmChangeRegister", text);
}

QString operationLabel(const QString &kind)
{
	static const QHash<QString, QString> labels {
		{"instruction", tr("Instruction")},
		{"add-table", tr("Add table")}, {"delete-table", tr("Delete table")}, {"rename-table", tr("Rename table")},
		{"add-column", tr("Add column")}, {"delete-column", tr("Delete column")}, {"rename-column", tr("Rename column")},
		{"change-type", tr("Change type")}, {"change-type-parameters", tr("Change type parameters")},
		{"change-not-null", tr("Change NOT NULL")}, {"add-constraint", tr("Add constraint")},
		{"delete-constraint", tr("Delete constraint")}, {"change-constraint", tr("Change constraint")}
	};
	return labels.value(kind, kind);
}
}

void Mdm::showChangeRegister(ModelWidget *widget)
{
	auto &change_register = widget->getDatabaseModel()->getChangeRegister();
	if(!change_register.isEnabled())
	{
		QMessageBox::information(widget, tr("Change register"),
								tr("Open or save a model named changes.dbm to start tracking migration changes."));
		return;
	}

	try
	{
		if(change_register.refresh(true))
			widget->setModified(true);
	}
	catch(Exception &error)
	{
		QMessageBox::warning(widget, tr("Change register"), error.getErrorMessage());
		return;
	}

	QDialog dialog(widget);
	dialog.setWindowTitle(tr("Change register"));
	dialog.resize(1000, 480);
	auto *layout = new QVBoxLayout(&dialog);
	auto *inactive = new QCheckBox(tr("Show inactive"), &dialog);
	layout->addWidget(inactive);

	auto *grid = new QTableWidget(&dialog);
	grid->setColumnCount(6);
	grid->setHorizontalHeaderLabels({tr("Status"), tr("Operation"), tr("Table"), tr("Object"), tr("Change"), tr("Migration instruction")});
	grid->setSelectionBehavior(QAbstractItemView::SelectRows);
	grid->setSelectionMode(QAbstractItemView::SingleSelection);
	grid->setEditTriggers(QAbstractItemView::NoEditTriggers);
	grid->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
	grid->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Stretch);
	layout->addWidget(grid);

	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
	auto *add = buttons->addButton(tr("Add instruction"), QDialogButtonBox::ActionRole);
	auto *edit_note = buttons->addButton(tr("Edit instruction"), QDialogButtonBox::ActionRole);
	auto *remove = buttons->addButton(tr("Remove instruction"), QDialogButtonBox::ActionRole);
	auto *up = buttons->addButton(tr("Move up"), QDialogButtonBox::ActionRole);
	auto *down = buttons->addButton(tr("Move down"), QDialogButtonBox::ActionRole);
	auto *restore = buttons->addButton(tr("Restore table"), QDialogButtonBox::ActionRole);
	auto *clear = buttons->addButton(tr("Clear register"), QDialogButtonBox::ActionRole);
	layout->addWidget(buttons);

	QList<MigrationEntry> visible;
	const auto updateButtons = [&] {
		const auto row = grid->currentRow();
		const auto selected = row >= 0 && row < visible.size();
		const bool writable = !widget->getDatabaseModel()->isProtected();
		add->setEnabled(writable);
		edit_note->setEnabled(writable && selected);
		remove->setEnabled(writable && selected && visible.at(row).kind == QStringLiteral("instruction"));
		restore->setEnabled(writable && selected && visible.at(row).active && visible.at(row).kind == QStringLiteral("delete-table"));
		up->setEnabled(writable && selected && row > 0);
		down->setEnabled(writable && selected && row + 1 < visible.size());
		clear->setEnabled(writable && !change_register.entries(true).isEmpty());
	};
	const auto display = [&](const QString &selected = {}) {
		const QSignalBlocker blocker(grid);
		visible = change_register.entries(inactive->isChecked());
		grid->setRowCount(static_cast<int>(visible.size()));
		int row = 0, selected_row = -1;
		for(const auto &entry : visible)
		{
			const auto summary = entry.before.isEmpty() ? entry.after : entry.after.isEmpty() ? entry.before :
								 tr("%1 → %2").arg(entry.before, entry.after);
			const QStringList fields {entry.active ? tr("Active") : tr("Inactive"), operationLabel(entry.kind),
									  entry.table, entry.object, summary, entry.instruction};
			for(int col = 0; col < fields.size(); ++col)
			{
				auto *item = new QTableWidgetItem(fields.at(col));
				item->setToolTip(fields.at(col));
				grid->setItem(row, col, item);
			}
			if(entry.id == selected)
				selected_row = row;
			++row;
		}
		if(selected_row >= 0)
			grid->selectRow(selected_row);
		else if(!visible.isEmpty())
			grid->selectRow(0);
		updateButtons();
	};
	const auto editInstruction = [&] {
		const auto row = grid->currentRow();
		if(row < 0 || row >= visible.size() || widget->getDatabaseModel()->isProtected())
			return;
		const auto selected = visible.at(row);
		bool accepted = false;
		const auto text = QInputDialog::getMultiLineText(&dialog, tr("Edit instruction"), tr("Migration instruction"),
													   selected.instruction, &accepted);
		if(accepted && text != selected.instruction)
		{
			change_register.setInstruction(selected.id, text);
			change_register.refresh();
			widget->setModified(true);
			display(selected.id);
		}
	};

	QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
	QObject::connect(inactive, &QCheckBox::toggled, &dialog, [&] {
		display(grid->currentRow() < 0 ? QString() : visible.at(grid->currentRow()).id);
	});
	QObject::connect(grid, &QTableWidget::itemSelectionChanged, &dialog, updateButtons);
	QObject::connect(grid, &QTableWidget::itemDoubleClicked, &dialog, editInstruction);
	QObject::connect(edit_note, &QPushButton::clicked, &dialog, editInstruction);
	QObject::connect(add, &QPushButton::clicked, &dialog, [&] {
		bool accepted = false;
		const auto text = QInputDialog::getMultiLineText(&dialog, tr("Add instruction"), tr("Migration instruction"), {}, &accepted);
		if(accepted && !text.trimmed().isEmpty())
		{
			const auto id = change_register.addInstruction(text);
			widget->setModified(true);
			display(id);
		}
	});
	QObject::connect(remove, &QPushButton::clicked, &dialog, [&] {
		change_register.removeInstruction(visible.at(grid->currentRow()).id);
		widget->setModified(true);
		display();
	});
	const auto move = [&](int direction) {
		const auto row = grid->currentRow();
		const auto id = visible.at(row).id;
		change_register.move(id, visible.at(row + direction).id);
		widget->setModified(true);
		display(id);
	};
	QObject::connect(up, &QPushButton::clicked, &dialog, [&] { move(-1); });
	QObject::connect(down, &QPushButton::clicked, &dialog, [&] { move(1); });
	QObject::connect(restore, &QPushButton::clicked, &dialog, [&] {
		try
		{
			if(change_register.restoreTable(visible.at(grid->currentRow()).id))
			{
				widget->setModified(true);
				display();
			}
		}
		catch(Exception &error)
		{
			QMessageBox::warning(&dialog, tr("Restore table"), error.getErrorMessage());
		}
	});
	QObject::connect(clear, &QPushButton::clicked, &dialog, [&] {
		if(QMessageBox::question(&dialog, tr("Clear register"),
								tr("Clear all entries and use the current diagram as the new migration baseline?")) == QMessageBox::Yes)
		{
			change_register.clear();
			widget->setModified(true);
			display();
		}
	});
	display();
	dialog.exec();
}
