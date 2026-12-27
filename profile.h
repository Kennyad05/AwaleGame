#ifndef PROFILE_H
#define PROFILE_H

/*
 * A profile = what the server remembers about a USERNAME, independently of
 * whether that user is currently connected: bio, friends, private mode.
 * (A Client, in server.h, is one network connection; it points to its profile.)
 */

#include "common.h"

#define MAX_PROFILES   200
#define BIO_LINES      10
#define BIO_LINE_LEN   80
#define MAX_FRIENDS    20

typedef struct {
    char name[MAX_NAME + 1];
    char bio[BIO_LINES][BIO_LINE_LEN + 1];
    int bio_lines;
    char friends[MAX_FRIENDS][MAX_NAME + 1];   /* people allowed to watch my private games */
    int n_friends;
    int private_mode;                          /* 1 = only friends can watch my games */
} Profile;

typedef struct {
    Profile items[MAX_PROFILES];
    int count;
} ProfileTable;

/* Find a profile by username (case-insensitive), or NULL. */
Profile *profile_find(ProfileTable *t, const char *name);

/* Find the profile, or create an empty one. NULL if the table is full. */
Profile *profile_get_or_create(ProfileTable *t, const char *name);

/* 1 if name is in p's friend list. */
int profile_is_friend(const Profile *p, const char *name);

/* Returns 0 on success, -1 if already a friend, -2 if the list is full. */
int profile_add_friend(Profile *p, const char *name);

/* Returns 0 on success, -1 if name was not a friend. */
int profile_remove_friend(Profile *p, const char *name);

/* Returns 0 on success, -1 if the bio is full, -2 if the line is too long,
 * -3 if it contains non-ASCII / control characters. */
int profile_add_bio_line(Profile *p, const char *text);

void profile_clear_bio(Profile *p);

#endif
