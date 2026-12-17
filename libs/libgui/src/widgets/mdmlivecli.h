/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDMLIVECLI_H
#define MDMLIVECLI_H

#include <QStringList>
#include "guiglobal.h"

class MainWindow;

namespace Mdm
{
void __libgui startLiveCli(MainWindow &window);
int __libgui runLiveCli(const QStringList &arguments);
}

#endif
