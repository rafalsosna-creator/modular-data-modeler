/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDMCHANGEREGISTER_H
#define MDMCHANGEREGISTER_H

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QSet>
#include <QStringList>
#include <functional>
#include <memory>
#include <optional>
#include "coreglobal.h"

class DatabaseModel;
class BaseObject;
class Table;
class Column;
class OperationList;
enum class ObjectType: unsigned;

namespace Mdm
{
enum class MigrationTableStatus { Existing, New, Draft, InheritedDraft };

__libcore QString migrationTableStatusLabel(MigrationTableStatus status);

struct MigrationEntry
{
	QString id, kind, table, object, before, after, instruction;
	bool active = true;
	QDateTime created_at, instruction_changed_at;
	MigrationTableStatus table_status = MigrationTableStatus::Existing;
	std::optional<bool> column_draft;
	QString current_table;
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
		QByteArray previewState() const;
		bool refresh(bool restore_column_order = false);
		void rememberRemoval(Table *table);
		QList<MigrationEntry> entries(bool show_inactive) const;
		MigrationTableStatus tableStatus(Table *table) const;
		QString toggleTableDraft(Table *table);
		QHash<unsigned, bool> columnDrafts(Table *table) const;
		QString toggleColumnDraft(Column *column);
		QString addInstruction(const QString &instruction);
		void setInstruction(const QString &id, const QString &instruction);
		void removeInstruction(const QString &id);
		void clearInstruction(const QString &id);
		void move(const QString &id, const QString &relative_to);
		bool canRestoreTable(const QString &id) const;
		Table *restoreTable(const QString &id, OperationList *operations = nullptr);
		bool canRevert(const QString &id) const;
		Table *revert(const QString &id, OperationList *operations = nullptr,
			const std::function<void(Table *, const QString &, const QString &)> &rename_module = {});
		void clear();
		QString originalTableName(Table *table) const;
		QString originalKeyName(Table *table) const;
		bool keepWhenRemoved(Table *table);
		bool isDeletedInDraft(const QString &name) const;
		QString deletedTableKeyName(const QString &name) const;
		void acceptProjectedTableDeletion(const QString &name);
		void rebaseColumns(Table *live, Table *projected, QStringList &actions, QStringList *warnings = nullptr);
		void acceptProjectedTable(Table *table);
		void acceptProjectedDeclaration(BaseObject *object);
		void forgetProjectedDeclaration(BaseObject *object);
		bool rebaseProjectedDeclaration(BaseObject *projected, const QSet<QString> &projected_names, QStringList &actions);
		bool acceptProjectedDeclarationRemoval(ObjectType type, const QString &name, QStringList &actions);

	private:
		QByteArray serialise(bool include_baseline) const;
		struct Data;
		std::unique_ptr<Data> data;
};
}

#endif
