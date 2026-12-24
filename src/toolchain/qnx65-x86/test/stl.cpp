#include <map>
#include <set>
#include <list>
#include <unordered_map>
#include <string>
#include <memory>
#include <functional>
#include <algorithm>
#include <stdio.h>
int main() {
  std::map<std::string,int> m; m["b"]=2; m["a"]=1; std::set<int> s; s.insert(3); s.insert(1);
  std::unordered_map<std::string,int> u; for (int i=0;i<50;++i) u[std::to_string(i)]=i;
  std::list<int> l; l.push_back(5); l.push_back(4); l.sort(); auto p=std::make_shared<int>(7);
  std::function<int(int)> f=[&](int x){ return x+*p; };
  printf("%s %d %d %d %d\n", m.begin()->first.c_str(), *s.begin(), u["42"], l.front(), f(1)); return 0; }
