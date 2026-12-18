/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDMPROJECTION_H
#define MDMPROJECTION_H
#include "guiglobal.h"
#include <QStringList>
#include <QJsonObject>
class ModelWidget;
namespace Mdm
{
struct StagedProjection
{
	QString filename;
	QJsonObject report;
};

StagedProjection stageLiveProjection(ModelWidget *model, const QString &operation,
									 const QString &connection_file, const QStringList &roots, const QString &workspace);
__libgui int runProjectionBatch(const QStringList &arguments);
__libgui QString showProjectionDialog(ModelWidget *model, const QString &workspace);
}
#endif
