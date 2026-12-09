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
    int profile_sort;
    int window_x;
    int window_y;
    int window_w;
    int window_h;
    bool window_has_pos;
    bool window_maximized;
    char last_profile[64];
} Config;

bool config_load(Config *config, const char *data_dir);
bool config_save(const Config *config);
void config_free(Config *config);

#endif
