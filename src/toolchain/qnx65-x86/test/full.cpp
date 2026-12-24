// everything the light compiler could not do: exceptions, RTTI, iostream, std::thread
#include <iostream>
#include <sstream>
#include <fstream>
#include <iomanip>
#include <stdexcept>
#include <typeinfo>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <future>
#include <chrono>
#include <regex>
#include <map>
#include <string>
#include <vector>
#include <memory>
struct Base { virtual ~Base() {} virtual int id() const { return 1; } };
struct Der : Base { int id() const override { return 2; } };
static int dtors;
struct Guard { ~Guard() { ++dtors; } };
__attribute__((noinline)) static void deep(int n) { Guard g; if (!n) throw std::runtime_error("deep"); deep(n - 1); }
static std::string at_start = [] { try { deep(3); } catch (const std::exception &e) { return std::string(e.what()); } return std::string("none"); }();
thread_local int tl = 5;
static int bad;
static void check(const char *what, bool ok) { std::cout << (ok ? "ok   " : "FAIL ") << what << std::endl; if (!ok) ++bad; }
int main() {
    check("throw inside a static constructor", at_start == "deep" && dtors == 4);
    dtors = 0; bool got = false;
    try { deep(50); } catch (const std::logic_error &) {} catch (const std::exception &e) { got = std::string(e.what()) == "deep"; }
    check("throw through 51 frames, destructors run", got && dtors == 51);
    got = false; try { std::vector<int>(3).at(9); } catch (const std::out_of_range &) { got = true; } check("out_of_range from the library", got);
    got = false; try { try { throw 7; } catch (...) { throw; } } catch (int v) { got = v == 7; } check("rethrow", got);
    std::unique_ptr<Base> b(new Der); check("dynamic_cast / typeid", dynamic_cast<Der *>(b.get()) && typeid(*b) == typeid(Der) && b->id() == 2);
    got = false; std::unique_ptr<Base> y(new Base); try { dynamic_cast<Der &>(*y); } catch (const std::bad_cast &) { got = true; } check("bad_cast", got);
    std::ostringstream o; o << std::fixed << std::setprecision(2) << 3.14159 << ' ' << std::hex << 255 << ' ' << 1234567890123LL; check("ostringstream", o.str() == "3.14 ff 11f71fb04cb");
    std::istringstream i("12 3.5 abc"); int a; double d; std::string w; i >> a >> d >> w; check("istringstream", a == 12 && d == 3.5 && w == "abc");
    { std::ofstream f("/tmp/qnxfull.txt"); f << "line1\nline2\n"; } std::ifstream f("/tmp/qnxfull.txt"); std::string l; std::getline(f, l); std::getline(f, l); check("fstream", l == "line2");
    std::mutex m; int n = 0; std::vector<std::thread> ts;
    for (int t = 0; t < 4; ++t) ts.emplace_back([&] { for (int k = 0; k < 10000; ++k) { std::lock_guard<std::mutex> g(m); ++n; } tl = 9; });
    for (auto &t : ts) t.join(); check("4 threads with a mutex", n == 40000); check("thread_local", tl == 5);
    auto fut = std::async(std::launch::async, []() -> int { throw std::runtime_error("from thread"); });
    got = false; try { fut.get(); } catch (const std::runtime_error &e) { got = std::string(e.what()) == "from thread"; } check("exception carried out of a thread", got);
    std::condition_variable cv; std::unique_lock<std::mutex> lk(m); auto t0 = std::chrono::steady_clock::now();
    cv.wait_for(lk, std::chrono::milliseconds(60)); std::this_thread::sleep_for(std::chrono::milliseconds(40));
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count(); check("wait_for + sleep_for", ms >= 95 && ms < 600);
    std::recursive_mutex rm; rm.lock(); check("recursive_mutex", rm.try_lock()); rm.unlock(); rm.unlock();
    std::smatch sm; std::string s = "route 12 to 345"; check("regex", std::regex_search(s, sm, std::regex("(\\d+)\\D+(\\d+)")) && sm[2] == "345");
    check("stoi / to_string", std::stoi("42") == 42 && std::to_string(1.5) == "1.500000");
    std::cout << (bad ? "full: FAILED" : "full: all passed") << std::endl;
    return bad;
}
