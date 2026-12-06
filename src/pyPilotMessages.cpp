#include <pyPilotMessages.h>

pyPilotMessage message;

bool parseMessage(const char *input) {
    char cmd[MAX_LEN], val[MAX_LEN];
    if (sscanf(input, "ap.%19[^=]=%19s", cmd, val) == 2) {
        strncpy(message.header, cmd, MAX_LEN);
        strncpy(message.value, val, MAX_LEN);
        return true;
    }
    return false;
}