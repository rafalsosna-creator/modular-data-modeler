/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDMCHANGEREGISTER_H
#define MDMCHANGEREGISTER_H

#include <QList>
#include <QStringList>
#include <memory>
#include "coreglobal.h"

class DatabaseModel;
class Table;

namespace Mdm
{
struct MigrationEntry
{
	QString id, kind, table, object, before, after, instruction;
	bool active = true;
};

class __libcore ChangeRegister
{
	public:
		explicit ChangeRegister(DatabaseModel *model);
		~ChangeRegister();
		bool isEnabled() const;
		void enable(const QString &filename);
		void load(const QString &filename, const QString &xml);
		QByteArray save();
		bool refresh(bool restore_column_order = false);
		void rememberRemoval(Table *table);
		QList<MigrationEntry> entries(bool show_inactive) const;
		QString addInstruction(const QString &instruction);
		void setInstruction(const QString &id, const QString &instruction);
		void removeInstruction(const QString &id);
		void move(const QString &id, const QString &relative_to);
		Table *restoreTable(const QString &id);
		void clear();

	private:
		struct Data;
		std::unique_ptr<Data> data;
};
}

#endif
