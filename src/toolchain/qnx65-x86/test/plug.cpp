#include <string>
#include <map>
#include <stdexcept>
static std::map<std::string, int> g{{"a", 40}, {"b", 1}};   // needs the constructor to have run
extern "C" int plug_test() { try { g.at("zz"); } catch (const std::out_of_range &) { return g["a"] + g["b"] + 1; } return 0; }
