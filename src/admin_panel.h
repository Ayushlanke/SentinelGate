#ifndef ADMIN_PANEL_H
#define ADMIN_PANEL_H

#include <Arduino.h>

void adminPanelStart(const String& password);
void adminPanelStop();
bool adminPanelIsRunning();

#endif // ADMIN_PANEL_H
