#include <string.h>
#include <stdio.h>

#ifndef PARSE_H
    #define PARSE_H

    #define MAX_CMD 10
    #define MAX_LEN 20

    typedef struct {
        char header[MAX_LEN];
        char value[MAX_LEN];
    } pyPilotMessage;

    extern pyPilotMessage message;

    bool parseMessage(const char *input);
#endif
