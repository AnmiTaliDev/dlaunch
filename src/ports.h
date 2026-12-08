#ifndef DLAUNCH_PORTS_H
#define DLAUNCH_PORTS_H

#include "util.h"

typedef enum {
    FAMILY_GENERIC,
    FAMILY_ZDOOM,
    FAMILY_DSDA,
    FAMILY_WOOF,
    FAMILY_CHOCOLATE,
    FAMILY_COUNT
} PortFamily;

typedef struct {
    const char *label;
    const char *args;
} PortOption;

typedef struct {
    const char *id;
    const char *label;
    const char *savedir_flag;
    const char *save_pattern;
    bool load_by_slot;
    bool load_by_name;
    bool levelstat;
    const PortOption *compat;
    int compat_count;
    const PortOption *modes;
    int mode_count;
    const char *shotdir_flag;
} FamilyInfo;

typedef struct {
    char name[64];
    char path[PATH_LEN];
    PortFamily family;
} Port;

typedef struct {
    Port *items;
    int count;
    int cap;
} PortList;

const FamilyInfo *family_info(PortFamily family);
PortFamily family_from_id(const char *id);
PortFamily family_guess(const char *exe_path);
void port_default_name(char *dst, size_t size, const char *exe_path);

Port *portlist_add(PortList *list, const char *name, const char *path, PortFamily family);
void portlist_remove(PortList *list, int index);
Port *portlist_find(PortList *list, const char *name);
int portlist_detect(PortList *list);

#endif
