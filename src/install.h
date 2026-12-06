#ifndef DLAUNCH_INSTALL_H
#define DLAUNCH_INSTALL_H

#include <SDL3/SDL.h>

bool install_available(void);
bool install_run(char *target, size_t target_size, char *error, size_t error_size);

#endif
