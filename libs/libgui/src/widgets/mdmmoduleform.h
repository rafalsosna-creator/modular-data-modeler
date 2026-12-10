/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDMMODULEFORM_H
#define MDMMODULEFORM_H

#include "mdm.h"

class OperationList;
class QWidget;

namespace Mdm
{

bool createModuleFromDrag(QWidget *parent, DatabaseModel *model, OperationList *operations,
						  Table *start, Kind kind, const QPointF &position, int scene_index);

}

#endif
