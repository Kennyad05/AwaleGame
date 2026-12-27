#ifndef COMMANDS_H
#define COMMANDS_H

#include "server.h"

/* Parse one line sent by a client and run the matching command. */
void command_handle(Server *s, Client *c, char *line);

#endif
