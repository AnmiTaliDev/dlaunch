#ifndef DLAUNCH_PROFILE_H
#define DLAUNCH_PROFILE_H

#include "util.h"

#define SKILL_COUNT 5

typedef enum {
    SORT_NAME,
    SORT_RECENT,
    SORT_PLAYED,
    SORT_COUNT
} ProfileSort;

typedef struct {
    char path[PATH_LEN];
    bool enabled;
} ModFile;

typedef struct {
    char map[16];
    char kills[24];
    char items[24];
    char secrets[24];
    char time[24];
} LevelStat;

typedef struct {
    char id[64];
    char dir[PATH_LEN];
    char name[128];
    char port[64];
    char iwad[PATH_LEN];
    ModFile *mods;
    int mod_count;
    int mod_cap;
    int skill;
    char map[16];
    char mode[64];
    char compat[64];
    bool fast;
    bool respawn;
    bool nomonsters;
    bool record;
    char args[512];
    char tags[96];
    bool favorite;
    int64_t play_seconds;
    int64_t last_run;
    LevelStat stat;
} Profile;

typedef struct {
    Profile **items;
    int count;
    int cap;
    ProfileSort sort;
} ProfileList;

void profiles_load(ProfileList *list, const char *data_dir);
void profiles_free(ProfileList *list);
void profiles_sort(ProfileList *list);
const char *profile_sort_id(ProfileSort sort);
const char *profile_sort_label(ProfileSort sort);
ProfileSort profile_sort_from_id(const char *id);
bool profile_matches(const Profile *profile, const char *query);
int profiles_index_of(const ProfileList *list, const char *id);

Profile *profile_create(ProfileList *list, const char *data_dir, const char *name);
Profile *profile_duplicate(ProfileList *list, const char *data_dir, const Profile *src);
void profile_delete(ProfileList *list, int index);
bool profile_save(const Profile *profile);
bool profile_export(const Profile *profile, const char *path);
Profile *profile_import(ProfileList *list, const char *data_dir, const char *path);

void profile_subdir(const Profile *profile, const char *name, char *dst, size_t size);
void profile_add_mod(Profile *profile, const char *path);
void profile_remove_mod(Profile *profile, int index);
void profile_move_mod(Profile *profile, int from, int to);

#endif
