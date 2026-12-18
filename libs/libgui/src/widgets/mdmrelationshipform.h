/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDMRELATIONSHIPFORM_H
#define MDMRELATIONSHIPFORM_H

#include "guiglobal.h"
#include "mdm.h"

class OperationList;
class QWidget;

namespace Mdm
{

struct MembershipEnds
{
	Table *parent;
	Table *child;
};

bool applyModuleConnection(DatabaseModel *model, OperationList *operations, Kind kind, Table *start, Table *end,
						   const QString &label, bool mandatory, bool outside_path,
						   BaseRelationship *previous = nullptr, std::optional<MembershipEnds> membership = {});
bool changeModuleRelationshipKind(DatabaseModel *model, OperationList *operations,
								  BaseRelationship *relationship, Kind target_kind);
bool removeModuleRelationship(DatabaseModel *model, OperationList *operations,
							   BaseRelationship *relationship, bool keep_path = false);
bool isModuleMembership(DatabaseModel *model, Table *parent, Table *child);
bool moveModule(DatabaseModel *model, OperationList *operations, Table *child, Table *parent);

__libgui bool connectModules(QWidget *parent, DatabaseModel *model, OperationList *operations, Kind kind,
					Table *start, Table *end, BaseRelationship *replaced = nullptr,
					std::optional<MembershipEnds> original_membership = {}, bool outside_path_selected = false);

__libgui bool convertModuleRelationship(QWidget *parent, DatabaseModel *model, OperationList *operations,
									   BaseRelationship *relationship, Kind target_kind);
bool disconnectModuleRelationship(QWidget *parent, DatabaseModel *model, OperationList *operations,
								  BaseRelationship *relationship, bool keep_path = false);
QString disconnectModuleMembership(DatabaseModel *model, OperationList *operations, Table *parent, Table *child);
QString removeModule(DatabaseModel *model, OperationList *operations, Table *table);
QString removeLanguageExtension(DatabaseModel *model, OperationList *operations, Table *table);
void applyProjectedModuleIdentity(DatabaseModel *model, Table *table, const QString &name, const QString &full_id,
								  OperationList *operations = nullptr);
enum class TableKind;

struct ModuleIdentityUpdate
{
	std::optional<QString> name, mnemonic, path, description;
	std::optional<TableKind> kind;
};

bool updateModuleIdentity(DatabaseModel *model, OperationList *operations, Table *table, const ModuleIdentityUpdate &update);
bool editModuleIdentity(QWidget *parent, DatabaseModel *model, OperationList *operations, Table *table);
QString removeFoldedCatalogLinks(DatabaseModel *model, OperationList *operations,
								 const std::vector<BaseRelationship *> &relationships, const std::vector<Column *> &columns);
bool editRelationshipLabel(QWidget *parent, DatabaseModel *model, OperationList *operations, BaseRelationship *relationship);
QString setRelationshipSuffix(DatabaseModel *model, OperationList *operations, BaseRelationship *relationship, const QString &suffix);
QString setRelationshipMandatory(DatabaseModel *model, OperationList *operations, BaseRelationship *relationship, bool mandatory);
struct RootSetting
{
	QString previous_mnemonic;
	QString name;
	QString mnemonic;
};

__libgui QString configureDefaultRoots(DatabaseModel *model, OperationList *operations, BaseObject *default_schema,
							  const std::vector<RootSetting> &settings);

}

#endif
