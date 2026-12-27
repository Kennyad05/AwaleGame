#include <string.h>
#include <strings.h>
#include "profile.h"

Profile *profile_find(ProfileTable *t, const char *name)
{
    for (int i = 0; i < t->count; i++)
        if (strcasecmp(t->items[i].name, name) == 0)
            return &t->items[i];
    return NULL;
}

Profile *profile_get_or_create(ProfileTable *t, const char *name)
{
    Profile *p = profile_find(t, name);
    if (p != NULL)
        return p;
    if (t->count >= MAX_PROFILES)
        return NULL;

    p = &t->items[t->count++];
    memset(p, 0, sizeof *p);
    strncpy(p->name, name, MAX_NAME);
    return p;
}

int profile_is_friend(const Profile *p, const char *name)
{
    for (int i = 0; i < p->n_friends; i++)
        if (strcasecmp(p->friends[i], name) == 0)
            return 1;
    return 0;
}

int profile_add_friend(Profile *p, const char *name)
{
    if (profile_is_friend(p, name))
        return -1;
    if (p->n_friends >= MAX_FRIENDS)
        return -2;
    strncpy(p->friends[p->n_friends], name, MAX_NAME);
    p->friends[p->n_friends][MAX_NAME] = '\0';
    p->n_friends++;
    return 0;
}

int profile_remove_friend(Profile *p, const char *name)
{
    for (int i = 0; i < p->n_friends; i++) {
        if (strcasecmp(p->friends[i], name) == 0) {
            /* move the last friend into the freed place */
            p->n_friends--;
            strcpy(p->friends[i], p->friends[p->n_friends]);
            return 0;
        }
    }
    return -1;
}

int profile_add_bio_line(Profile *p, const char *text)
{
    if (p->bio_lines >= BIO_LINES)
        return -1;
    if (strlen(text) > BIO_LINE_LEN)
        return -2;
    for (const char *c = text; *c; c++)
        if (*c < 32 || *c > 126)   /* printable ASCII only */
            return -3;
    strcpy(p->bio[p->bio_lines++], text);
    return 0;
}

void profile_clear_bio(Profile *p)
{
    p->bio_lines = 0;
}
