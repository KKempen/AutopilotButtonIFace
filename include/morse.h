#include <Arduino.h>
#include <string.h>

#ifndef MORSE_H
    #define MORSE_H

    #define BUZZER D5

    void flashMessage(const char* message);
    void flashSequence(const char* sequence); 
    void flashDotOrDash(char dotOrDash); 
#endif