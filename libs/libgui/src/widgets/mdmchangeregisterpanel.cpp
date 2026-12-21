/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#include "mdmchangeregisterpanel.h"
#include "modelwidget.h"
#include "guiutilsns.h"
#include "mdmrelationshipform.h"
#include "mdmverification.h"
#include "mdmdiagramglyphs.h"
#include <QCheckBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QStyle>
#include <QInputDialog>
#include <QLabel>
#include <QListWidget>
#include <QLocale>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScopeGuard>
#include <QToolButton>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QScrollBar>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>

namespace
{
QString registerText(const char *text)
{
	return QCoreApplication::translate("MdmChangeRegister", text);
}

QString operationLabel(const QString &kind)
{
	static const QHash<QString, QString> labels {
		{"instruction", registerText("Instruction")},
		{"add-table", registerText("Add table")}, {"delete-table", registerText("Delete table")},
		{"rename-table", registerText("Rename table")}, {"add-column", registerText("Add column")},
		{"delete-column", registerText("Delete column")}, {"rename-column", registerText("Rename column")},
		{"change-type", registerText("Change type")}, {"change-type-parameters", registerText("Change type parameters")},
		{"change-not-null", registerText("Change NOT NULL")}, {"change-identity", registerText("Change identity")}, {"change-constraint", registerText("Change constraint")},
		{"add-constraint", registerText("Add constraint")}, {"delete-constraint", registerText("Delete constraint")},
		{"change-default", registerText("Change default")}, {"change-generated-expression", registerText("Change generated expression")},
		{"add-index", registerText("Add index")}, {"delete-index", registerText("Delete index")}, {"change-index", registerText("Change index")},
		{"add-trigger", registerText("Add technical trigger")}, {"delete-trigger", registerText("Delete technical trigger")},
		{"change-trigger", registerText("Change technical trigger")}, {"add-sequence", registerText("Add sequence")},
		{"delete-sequence", registerText("Delete sequence")}, {"change-sequence", registerText("Change sequence")},
		{"add-domain", registerText("Add domain")}, {"delete-domain", registerText("Delete domain")},
		{"change-domain", registerText("Change domain")},
		{"add-materialized-view", registerText("Add materialized view")}, {"delete-materialized-view", registerText("Delete materialized view")},
		{"change-materialized-view", registerText("Change materialized view")}
	};
	return labels.value(kind, kind);
}

QString changeDetails(const Mdm::MigrationEntry &entry)
{
	QStringList lines{operationLabel(entry.kind), entry.active ? registerText("Active") : registerText("Inactive")};
	const auto local_time = [](const QDateTime &value) {
		if(!value.isValid())
			return QStringLiteral("—");
		const auto local = value.toLocalTime();
		const QLocale locale;
		return locale.toString(local.date(), QLocale::ShortFormat) + ' ' + locale.toString(local.time(), "HH:mm");
	};
	lines << registerText("Entry created on %1").arg(local_time(entry.created_at))
		  << registerText("Instruction last changed on %1").arg(local_time(entry.instruction_changed_at));
	if(!entry.table.isEmpty())
		lines << registerText("Table: %1").arg(entry.table);
	if(!entry.object.isEmpty())
		lines << registerText("Object: %1").arg(entry.object);
	if(!entry.before.isEmpty())
		lines << registerText("Before") + '\n' + entry.before;
	if(!entry.after.isEmpty())
		lines << registerText("After") + '\n' + entry.after;
	return lines.join("\n\n");
}

QString cardIcon(const Mdm::MigrationEntry &entry)
{
	const auto &kind = entry.kind;
	if(kind == "instruction") return "txtfile";
	if(kind.endsWith("-table")) return "table";
	if(kind.endsWith("-index")) return "index";
	if(kind.endsWith("-trigger")) return "trigger";
	if(kind.endsWith("-sequence")) return "sequence";
	if(kind.endsWith("-domain")) return "domain";
	if(kind.endsWith("-materialized-view")) return "view";
	if(kind.endsWith("-constraint"))
	{
		if(entry.object.endsWith("_c") || entry.object.endsWith("_sc")) return "constraint_ck";
		if(entry.object.endsWith("_u")) return "constraint_uq";
		if(entry.object.endsWith("_e")) return "constraint_ex";
		return "constraint";
	}
	return "column";
}

QString shortText(const QString &value)
{
	const auto text = value.simplified();
	return text.size() > 84 ? text.left(81) + "…" : text;
}

QString changeSummary(const Mdm::MigrationEntry &entry, const QString &subject)
{
	if((entry.before.isEmpty() || entry.before == subject) && (entry.after.isEmpty() || entry.after == subject))
		return {};
	if(entry.before.isEmpty())
		return entry.after;
	if(entry.after.isEmpty() || entry.before == entry.after)
		return entry.before;
	return QStringLiteral("%1 → %2").arg(entry.before, entry.after);
}

QToolButton *iconButton(QWidget *parent, const QString &icon, const QString &label, const char *name, int size, bool compact = false)
{
	auto *button = new QToolButton(parent);
	button->setObjectName(name);
	button->setIcon(GuiUtilsNs::getIcon(icon));
	button->setIconSize(QSize(size, size));
	if(compact)
		button->setStyleSheet(QStringLiteral("QToolButton { qproperty-iconSize: %1px %1px; padding: 1px; }").arg(size));
	button->setToolTip(label);
	button->setAccessibleName(label);
	button->setAutoRaise(true);
	button->setFocusPolicy(Qt::StrongFocus);
	return button;
}

QLabel *badge(QWidget *parent, const QString &text, const QColor &color, bool filled = true)
{
	auto *label = new QLabel(text, parent);
	label->setTextFormat(Qt::PlainText);
	label->setAttribute(Qt::WA_TransparentForMouseEvents);
	label->setStyleSheet(QStringLiteral("QLabel { color: %1; background: %2; border: 1px solid %3; "
										"border-radius: 4px; padding: 1px 5px; }")
						 .arg(filled ? QStringLiteral("#ffffff") : color.name(),
							  filled ? color.name() : QStringLiteral("transparent"), color.name()));
	return label;
}

QLabel *cardLine(QWidget *parent, const QString &text)
{
	auto *label = new QLabel(shortText(text), parent);
	label->setTextFormat(Qt::PlainText);
	label->setWordWrap(true);
	label->setAttribute(Qt::WA_TransparentForMouseEvents);
	label->setToolTip(text);
	return label;
}

}

Mdm::ChangeRegisterPanel::ChangeRegisterPanel(QWidget *parent) : QWidget(parent)
{
	setObjectName("mdm_change_register_panel");
	setMinimumWidth(310);
	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(8, 8, 8, 8);
	auto *title = new QLabel(registerText("Change register"), this);
	auto font = title->font();
	font.setBold(true);
	title->setFont(font);
	layout->addWidget(title);

	auto *actions = new QHBoxLayout;
	const auto icon_size = style()->pixelMetric(QStyle::PM_ToolBarIconSize);
	add = iconButton(this, "add", registerText("Add instruction"), "mdm_register_add", icon_size);
	up = iconButton(this, "uparrow", registerText("Move up"), "mdm_register_move_up", icon_size);
	down = iconButton(this, "downarrow", registerText("Move down"), "mdm_register_move_down", icon_size);
	show_inactive = new QCheckBox(registerText("Show inactive"), this);
	show_inactive->setObjectName("mdm_register_show_inactive");
	actions->addWidget(add);
	actions->addWidget(show_inactive);
	actions->addStretch();
	actions->addWidget(up);
	actions->addWidget(down);
	layout->addLayout(actions);

	cards = new QListWidget(this);
	cards->setObjectName("mdm_register_cards");
	cards->setAccessibleName(registerText("Change register entries"));
	cards->setSelectionMode(QAbstractItemView::SingleSelection);
	cards->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	cards->setSpacing(4);
	cards->setStyleSheet("QListWidget::item { padding: 0px; border: 1px solid palette(midlight); border-radius: 4px; }");
	layout->addWidget(cards, 1);
	empty = new QLabel(this);
	empty->setWordWrap(true);
	empty->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
	layout->addWidget(empty, 1);

	connect(cards, &QListWidget::currentRowChanged, this, &ChangeRegisterPanel::updateButtons);
	connect(cards, &QListWidget::itemDoubleClicked, this, &ChangeRegisterPanel::editSelection);
	connect(show_inactive, &QCheckBox::toggled, this, [this] { displayEntries(selection() ? selection()->id : QString()); });
	connect(add, &QToolButton::clicked, this, &ChangeRegisterPanel::addInstruction);
	connect(up, &QToolButton::clicked, this, [this] { moveSelection(-1); });
	connect(down, &QToolButton::clicked, this, [this] { moveSelection(1); });
	displayEntries();
}

void Mdm::ChangeRegisterPanel::setModel(ModelWidget *widget)
{
	if(model == widget)
		return;
	disconnect(model_changed);
	model = widget;
	if(widget)
		model_changed = connect(widget, &ModelWidget::s_modelModified, this, &ChangeRegisterPanel::scheduleRefresh);
	const QSignalBlocker blocker(cards);
	cards->clear();
	visible_entries.clear();
	if(isVisible())
		refreshEntries();
	else
		updateButtons();
}

void Mdm::ChangeRegisterPanel::showEvent(QShowEvent *event)
{
	QWidget::showEvent(event);
	scheduleRefresh();
}

bool Mdm::ChangeRegisterPanel::eventFilter(QObject *object, QEvent *event)
{
	if(event->type() != QEvent::MouseButtonPress && event->type() != QEvent::MouseButtonDblClick)
		return QWidget::eventFilter(object, event);
	if(static_cast<QMouseEvent *>(event)->button() != Qt::LeftButton)
		return QWidget::eventFilter(object, event);
	const auto id = object->property("registerEntryId").toString();
	const auto found = std::find_if(visible_entries.cbegin(), visible_entries.cend(), [&](const MigrationEntry &entry) {
		return entry.id == id;
	});
	if(found == visible_entries.cend())
		return false;
	cards->setFocus(Qt::MouseFocusReason);
	cards->setCurrentRow(static_cast<int>(found - visible_entries.cbegin()));
	if(event->type() == QEvent::MouseButtonDblClick)
		editSelection();
	return true;
}

void Mdm::ChangeRegisterPanel::scheduleRefresh()
{
	if(!isVisible() || refresh_pending)
		return;
	refresh_pending = true;
	QTimer::singleShot(0, this, [this] {
		refresh_pending = false;
		if(isVisible())
			refreshEntries(selection() ? selection()->id : QString(), true);
	});
}

bool Mdm::ChangeRegisterPanel::writable() const
{
	return model && model->getDatabaseModel()->getChangeRegister().isEnabled() && !model->getDatabaseModel()->isProtected();
}

const Mdm::MigrationEntry *Mdm::ChangeRegisterPanel::selection() const
{
	const auto row = cards->currentRow();
	return row >= 0 && row < visible_entries.size() ? &visible_entries.at(row) : nullptr;
}

void Mdm::ChangeRegisterPanel::refreshEntries(const QString &selected_id, bool preserve_scroll)
{
	try
	{
		if(model)
			model->getDatabaseModel()->getChangeRegister().refresh();
	}
	catch(Exception &error)
	{
		displayEntries(selected_id, preserve_scroll);
		empty->setText(error.getErrorMessage());
		empty->show();
		return;
	}
	displayEntries(selected_id, preserve_scroll);
}

void Mdm::ChangeRegisterPanel::displayEntries(const QString &selected_id, bool preserve_scroll)
{
	const QString keep = selected_id;
	const auto scroll = cards->verticalScrollBar()->value();
	const bool enabled = model && model->getDatabaseModel()->getChangeRegister().isEnabled();
	const QSignalBlocker blocker(cards);
	visible_entries = enabled ? model->getDatabaseModel()->getChangeRegister().entries(show_inactive->isChecked()) : QList<MigrationEntry>{};
	cards->clear();
	int selected_row = -1;
	const bool write = writable();
	const QColor blue("#2864ab");
	const auto new_color = migrationTableStatusColor(MigrationTableStatus::New);
	for(const auto &entry : visible_entries)
	{
		const auto operation = operationLabel(entry.kind);
		auto *item = new QListWidgetItem(cards);
		item->setData(Qt::UserRole, entry.id);
		item->setData(Qt::AccessibleTextRole, changeDetails(entry));
		item->setToolTip(registerText("Double-click for details and the migration instruction."));

		auto *card = new QWidget(cards);
		card->setProperty("registerEntryId", entry.id);
		card->installEventFilter(this);
		auto *body = new QVBoxLayout(card);
		body->setContentsMargins(8, 6, 8, 6);
		body->setSpacing(4);
		auto *header = new QHBoxLayout;
		header->setSpacing(6);
		auto *icon = new QLabel(card);
		icon->setAttribute(Qt::WA_TransparentForMouseEvents);
		icon->setPixmap(GuiUtilsNs::getIcon(cardIcon(entry)).pixmap(15, 15));
		header->addWidget(icon);
		const QColor action_color = entry.kind == "instruction" ? blue :
			entry.kind.startsWith("delete-") ? QColor("#a83a45") :
			entry.kind.startsWith("add-") ? new_color :
			entry.kind.startsWith("rename-") ? QColor("#865616") : QColor("#61568c");
		if(entry.table_status != MigrationTableStatus::Existing || entry.column_draft)
		{
			auto *status = new QToolButton(card);
			const auto color_status = entry.column_draft ?
				(*entry.column_draft ? MigrationTableStatus::Draft : MigrationTableStatus::New) : entry.table_status;
			const auto text = entry.column_draft ?
				(*entry.column_draft ? registerText("Draft column") : registerText("New column")) :
				entry.table_status == MigrationTableStatus::New ? registerText("New table") :
				entry.table_status == MigrationTableStatus::Draft ? registerText("Draft table") : registerText("↳ Draft table");
			status->setObjectName(entry.column_draft ? "mdm_register_column_migration_status" : "mdm_register_migration_status");
			status->setText(text);
			status->setAccessibleName(operation + " · " + text);
			status->setEnabled(write);
			status->setStyleSheet(QStringLiteral("QToolButton { color: white; background: %1; border-radius: 4px; padding: 1px 5px; }")
									 .arg(migrationTableStatusColor(color_status).name()));
			header->addWidget(status);
			connect(status, &QToolButton::clicked, this, [this, entry] {
				if(!model)
					return;
				if(entry.column_draft)
				{
					if(auto *table = model->getDatabaseModel()->getTable(entry.current_table))
						model->toggleMigrationDraft(table->getColumn(entry.object));
				}
				else
					model->toggleMigrationDraft(model->getDatabaseModel()->getTable(entry.after));
			});
		}
		else
		{
			auto *action = badge(card, operation, action_color);
			action->setObjectName("mdm_register_operation_badge");
			header->addWidget(action);
		}
		header->addStretch();
		if(model->getDatabaseModel()->getChangeRegister().canRevert(entry.id))
		{
			const auto label = entry.kind == "delete-table" ? registerText("Restore table") : registerText("Revert change");
			auto *restore = iconButton(card, "undo", label, "mdm_register_restore", 14, true);
			restore->setEnabled(write);
			header->addWidget(restore);
			connect(restore, &QToolButton::clicked, this, [this, id = entry.id] { revertChange(id); });
		}
		body->addLayout(header);

		const auto subject = entry.kind == "delete-table" && !entry.before.isEmpty() ? entry.before :
			entry.object.isEmpty() || entry.object == entry.table ? entry.table :
			entry.table.isEmpty() ? entry.object : entry.table + " · " + entry.object;
		const auto caption = entry.kind.startsWith("rename-") ? (entry.object.isEmpty() ? QString() : entry.table) : subject;
		if(!caption.isEmpty())
			body->addWidget(cardLine(card, caption));
		if(entry.kind == "instruction")
			body->addWidget(cardLine(card, entry.instruction));
		else
		{
			const auto summary = changeSummary(entry, entry.object.isEmpty() ? subject : entry.object);
			if(!summary.isEmpty())
				body->addWidget(cardLine(card, summary));
			auto *footer = new QHBoxLayout;
			const bool has_instruction = !entry.instruction.trimmed().isEmpty();
			const auto outline = card->palette().color(QPalette::Base).lightness() > 128 ? blue : QColor("#83bafa");
			auto *status = badge(card, has_instruction ? registerText("Migration instruction added") :
								 registerText("No migration instruction"), has_instruction ? blue : outline, has_instruction);
			status->setObjectName("mdm_register_instruction_badge");
			footer->addWidget(status);
			footer->addStretch();
			body->addLayout(footer);
		}
		if(!entry.active)
			body->addWidget(cardLine(card, registerText("Inactive")));

		item->setSizeHint(card->sizeHint());
		cards->setItemWidget(item, card);
		if(entry.id == keep)
			selected_row = cards->count() - 1;
	}
	if(!visible_entries.isEmpty())
	{
		cards->setCurrentRow(preserve_scroll ? selected_row : qMax(0, selected_row));
		if(preserve_scroll)
		{
			cards->doItemsLayout();
			cards->verticalScrollBar()->setValue(scroll);
		}
		else
			cards->scrollToItem(cards->currentItem());
	}
	cards->setVisible(!visible_entries.isEmpty());
	empty->setVisible(visible_entries.isEmpty());
	empty->setText(!model ? registerText("Open a model to view its change register.") :
				   !enabled ? registerText("Open or save a model with a name ending in .changes.dbm to start tracking migration changes.") :
				   registerText("The change register has no visible entries."));
	show_inactive->setEnabled(enabled);
	updateButtons();
}

void Mdm::ChangeRegisterPanel::updateButtons()
{
	const auto *entry = selection();
	const bool write = writable();
	add->setEnabled(write);
	up->setEnabled(write && entry && cards->currentRow() > 0);
	down->setEnabled(write && entry && cards->currentRow() + 1 < visible_entries.size());
}

void Mdm::ChangeRegisterPanel::editSelection()
{
	const auto *entry = selection();
	if(!entry)
		return;
	const auto selected = *entry;
	const bool write = writable();
	QDialog dialog(this);
	dialog.setObjectName("mdm_register_entry_editor");
	dialog.setWindowTitle(registerText("Migration instruction"));
	dialog.resize(580, 475);
	auto *layout = new QVBoxLayout(&dialog);
	layout->addWidget(new QLabel(registerText("Change details"), &dialog));
	auto *details = new QPlainTextEdit(changeDetails(selected), &dialog);
	details->setObjectName("mdm_register_change_details");
	details->setReadOnly(true);
	layout->addWidget(details);
	auto *label = new QLabel(registerText("Migration instruction"), &dialog);
	auto *text = new QPlainTextEdit(selected.instruction, &dialog);
	text->setObjectName("mdm_register_instruction");
	text->setReadOnly(!write);
	label->setBuddy(text);
	layout->addWidget(label);
	layout->addWidget(text);
	auto *buttons = new QDialogButtonBox(write ? QDialogButtonBox::Ok | QDialogButtonBox::Cancel : QDialogButtonBox::Close, &dialog);
	constexpr int remove_instruction = 2;
	if(write && (selected.kind == "instruction" || !selected.instruction.trimmed().isEmpty()))
	{
		auto *remove = buttons->addButton(registerText("Remove instruction"), QDialogButtonBox::DestructiveRole);
		remove->setObjectName("mdm_register_remove");
		connect(remove, &QPushButton::clicked, &dialog, [&] { dialog.done(remove_instruction); });
	}
	connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
	layout->addWidget(buttons);
	text->setFocus();

	const auto result = dialog.exec();
	if(result == remove_instruction)
		removeInstruction(selected.id);
	else if(result == QDialog::Accepted && writable() && text->toPlainText() != selected.instruction)
	{
		model->getDatabaseModel()->getChangeRegister().setInstruction(selected.id, text->toPlainText());
		model->setModified(true);
		refreshEntries(selected.id);
	}
}

void Mdm::ChangeRegisterPanel::addInstruction()
{
	if(!writable())
		return;
	bool accepted = false;
	const auto text = QInputDialog::getMultiLineText(this, registerText("Add instruction"), registerText("Migration instruction"), {}, &accepted);
	if(accepted && writable() && !text.trimmed().isEmpty())
	{
		const auto id = model->getDatabaseModel()->getChangeRegister().addInstruction(text);
		model->setModified(true);
		displayEntries(id);
	}
}

void Mdm::ChangeRegisterPanel::removeInstruction(const QString &id)
{
	if(!writable())
		return;
	auto &reg = model->getDatabaseModel()->getChangeRegister();
	const auto entry = std::find_if(visible_entries.cbegin(), visible_entries.cend(), [&](const MigrationEntry &item) {
		return item.id == id;
	});
	if(entry == visible_entries.cend())
		return;
	reg.clearInstruction(id);
	model->setModified(true);
	displayEntries();
}

void Mdm::ChangeRegisterPanel::moveSelection(int direction)
{
	const auto *entry = selection();
	const auto destination = cards->currentRow() + direction;
	if(!writable() || !entry || destination < 0 || destination >= visible_entries.size())
		return;
	const auto id = entry->id;
	model->getDatabaseModel()->getChangeRegister().move(id, visible_entries.at(destination).id);
	model->setModified(true);
	displayEntries(id);
}

bool Mdm::revertRegisterChange(DatabaseModel *database, OperationList *operations, const QString &id)
{
	operations->startOperationChain(true);
	const auto finish = qScopeGuard([&] { operations->finishOperationChain(); });
	auto *table = database->getChangeRegister().revert(id, operations,
		[database, operations](Table *module, const QString &name, const QString &key) {
			applyProjectedModuleIdentity(database, module, name, key, operations);
		});
	if(!table)
		return false;
	if(id.endsWith(":delete-column"))
	{
		const auto previous = table->getObjects();
		Mdm::verify(database, table);
		for(auto type : {ObjectType::Constraint, ObjectType::Index})
			for(auto *artifact : *table->getObjectList(type))
				if(std::find(previous.cbegin(), previous.cend(), artifact) == previous.cend())
					operations->registerObject(artifact, Operation::ObjCreated, -1, table);
		database->getChangeRegister().refresh();
	}
	return true;
}

void Mdm::ChangeRegisterPanel::revertChange(const QString &id)
{
	if(!writable())
		return;
	try
	{
		if(revertRegisterChange(model->getDatabaseModel(), model->getOperationList(), id))
		{
			for(auto *scene : model->getScenes())
				scene->refreshModuleMemberships();
			model->setModified(true);
			emit model->s_objectModified();
			refreshEntries();
		}
	}
	catch(Exception &error)
	{
		QMessageBox::warning(this, registerText("Revert change"), error.getErrorMessage());
	}
	catch(const std::exception &error)
	{
		QMessageBox::warning(this, registerText("Revert change"), QString::fromUtf8(error.what()));
	}
}
