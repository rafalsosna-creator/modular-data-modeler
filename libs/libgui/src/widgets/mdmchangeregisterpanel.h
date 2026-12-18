/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDMCHANGEREGISTERPANEL_H
#define MDMCHANGEREGISTERPANEL_H

#include "guiglobal.h"
#include "mdmchangeregister.h"
#include <QPointer>
#include <QWidget>

class ModelWidget;
class DatabaseModel;
class OperationList;
class QCheckBox;
class QLabel;
class QListWidget;
class QToolButton;
class QShowEvent;

namespace Mdm
{
bool revertRegisterChange(DatabaseModel *database, OperationList *operations, const QString &id);

class __libgui ChangeRegisterPanel : public QWidget
{
	public:
		explicit ChangeRegisterPanel(QWidget *parent = nullptr);
		void setModel(ModelWidget *widget);

	protected:
		void showEvent(QShowEvent *event) override;
		bool eventFilter(QObject *object, QEvent *event) override;

	private:
		QPointer<ModelWidget> model;
		QMetaObject::Connection model_changed;
		QList<MigrationEntry> visible_entries;
		QListWidget *cards;
		QCheckBox *show_inactive;
		QLabel *empty;
		QToolButton *add, *up, *down;
		bool refresh_pending = false;

		bool writable() const;
		const MigrationEntry *selection() const;
		void scheduleRefresh();
		void refreshEntries(const QString &selected_id = {}, bool preserve_scroll = false);
		void displayEntries(const QString &selected_id = {}, bool preserve_scroll = false);
		void updateButtons();
		void editSelection();
		void addInstruction();
		void removeInstruction(const QString &id);
		void moveSelection(int direction);
		void revertChange(const QString &id);
};
}

#endif
