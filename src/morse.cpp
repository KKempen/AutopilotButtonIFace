#include "morse.h"
// Letters
char const *letters[] = {
    ".-", "-...", "-.-.", "-..", ".", "..-.", "--.", "....", "..",   // A-I
    ".---", "-.-", ".-..", "--", "-.", "---", ".--.", "--.-", ".-.", // J-R 
    "...", "-", "..-", "...-", ".--", "-..-", "-.--", "--.."         // S-Z
};
    
// Numbers
char const *numbers[] = {
    "-----", ".----", "..---", "...--", "....-",                    // 0-4
    ".....", "-....", "--...", "---..", "----."                     // 5-9
};

int dotDelay = 60;

void flashMessage(const char* message) {
    Serial.print("Flashing message: ");
    while(*message) {
        // Process char and move to next
        unsigned char c = *message;
        Serial.write(toupper(c));
        message++;
        
        if (c >= 'a' && c <= 'z') {
            flashSequence(letters[c - 'a']);
        } else if (c >= '0' && c <= '9') {
            flashSequence(numbers[c - '0']);
        } else if (c == ' ') {
            delay(dotDelay * 4);
        }
    }

    Serial.println();
}

void flashSequence(const char* sequence) {
    int i = 0;

    while (sequence[i] != '\0') {
        flashDotOrDash(sequence[i]);
        i++; 
    }
    // Intercharacter delay
    delay(dotDelay * 3);
}

void flashDotOrDash(char dotOrDash) {
    digitalWrite(BUZZER, HIGH); 
    
    if (dotOrDash == '.') {
        delay(dotDelay);
    } else {                // must be dash
        delay(dotDelay * 3); 
    }
    
    digitalWrite(BUZZER, LOW); 
    delay(dotDelay);
}