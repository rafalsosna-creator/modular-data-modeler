/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDMPROJECTION_H
#define MDMPROJECTION_H
#include "guiglobal.h"
#include <QStringList>
class ModelWidget;
namespace Mdm
{
__libgui int runProjectionBatch(const QStringList &arguments);
__libgui QString showProjectionDialog(ModelWidget *model, const QString &workspace);
}
#endif
