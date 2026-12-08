#ifndef DLAUNCH_RECORDS_H
#define DLAUNCH_RECORDS_H

#include "ports.h"
#include "profile.h"

typedef struct {
    char path[PATH_LEN];
    char title[64];
    int64_t mtime;
    int64_t size;
    int slot;
} Record;

typedef struct {
    Record *items;
    int count;
    int cap;
} RecordList;

void saves_scan(RecordList *list, const Profile *profile, PortFamily family);
void demos_scan(RecordList *list, const Profile *profile);
void shots_scan(RecordList *list, const Profile *profile);
void records_clear(RecordList *list);

bool levelstat_read(const char *path, LevelStat *out);

#endif
