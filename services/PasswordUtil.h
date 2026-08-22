#ifndef PASSWORD_UTIL_H
#define PASSWORD_UTIL_H

#include <string>

// Simple non-cryptographic hash, good enough for a college project.
// Real systems should use bcrypt/Argon2 instead.
inline std::string hashPin(const std::string& pin) {
    unsigned long hash = 5381;
    for (char c : pin) {
        hash = ((hash << 5) + hash) + static_cast<unsigned char>(c);
    }
    return std::to_string(hash);
}

#endif
