#include "../firmware/HexDeck/Join.h"
#include <cassert>
#include <cstring>
#include <initializer_list>
using namespace joining;
int main() {
    assert(kind(201,false,false)==Kind::Missing && kind(201,false,true)==Kind::FiveOnly && kind(0,false,true)==Kind::FiveOnly);
    for (int r:{14,15,202,204}) assert(kind(r,false,true)==Kind::Password);
    assert(kind(211,false,false)==Kind::Security && kind(203,false,false)==Kind::Refused && kind(200,false,false)==Kind::Weak);
    assert(kind(15,true,true)==Kind::Address && kind(0,false,false)==Kind::Silent);
    assert(kind(0,false,true,false)==Kind::Stuck && kind(201,false,false,false)==Kind::Missing);
    for (int k=0;k<=int(Kind::Address);++k) assert(strlen(what(Kind(k)))<=46 && strlen(advice(Kind(k)))<=46);
    puts("Join messages passed.");
}
