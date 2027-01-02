#pragma once
// No card in the host test.
#include "Arduino.h"
#include "FieldFormat.h"
struct File { explicit operator bool() const { return false; } size_t size() { return 0; } size_t readBytes(char*,size_t) { return 0; } };
struct { bool exists(const char*) { return false; } bool mkdir(const char*) { return false; } File open(const char*,const char*) { return {}; } } inline SD;
namespace field {
inline bool append(const char*,const std::string &,const std::vector<std::string> &) { return false; }
struct Card { bool mount() { return false; } };
struct RoundFile { bool begin(const char*,unsigned) { return false; } void line(const std::string &) {} bool commit() { return false; } };
}
