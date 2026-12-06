#ifndef DLAUNCH_CONFIG_H
#define DLAUNCH_CONFIG_H

#include "ports.h"
#include "util.h"

typedef struct {
    char data_dir[PATH_LEN];
    PortList ports;
    StrList iwad_dirs;
    StrList mod_dirs;
    bool minimize_while_running;
    bool quit_after_launch;
    bool write_levelstat;
    bool install_declined;
    char last_profile[64];
} Config;

bool config_load(Config *config, const char *data_dir);
bool config_save(const Config *config);
void config_free(Config *config);

#endif
