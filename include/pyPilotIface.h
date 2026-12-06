#ifndef PYPILOTIFACE_H
    #define PYPILOTIFACE_H
    enum commands {
        None,
        Inc1,
        Inc10,
        Dec1,
        Dec10,
        Auto,
        Standby,
        TackPort,
        TackStarboard 
    };

    struct status {
        float heading;
        float heading_command;
        float heading_error;
        bool  enabled;  
    };

    enum tillerPilotStatus {
        AUTO,
        STBY,
    };

    struct headers {
        const char * heading         = (const char *) "heading";
        const char * heading_command = (const char *) "heading_command";
        const char * heading_error   = (const char *) "heading_error";
        const char * enabled         = (const char *) "enabled";
        const char * mode            = (const char *) "mode";
    };
#endif