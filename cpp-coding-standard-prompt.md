# C++ Coding Standard - System Prompt

## CRITICAL RULES
1. PascalCase: types | camelCase: all methods, locals | m_ prefix: members
2. Smart pointers for ownership, raw pointers/references for non-ownership only
3. Initialize all variables at declaration
4. Use const everywhere possible
5. NEVER `using namespace` in headers
6. RAII for all resources
7. K&R braces (opening brace same line)
8. Platform code ONLY in Centlake Portable Runtime - NO #ifdef except _DEBUG

## NAMING

**Types:** PascalCase, no prefixes
```cpp
class UserAccount {};
struct Point3D {};
enum class Status {};
```

**Methods:** camelCase for all methods
```cpp
class Data {
public:
    void processData();
    int getCount() const;
private:
    void validateInput();
};
```

**Variables:** camelCase, m_ for members
```cpp
class Processor {
    int m_count = 0;           // Member
    void process() {
        int localCount = 0;    // Local
    }
};
```

**Constants:** constexpr/const with kPrefix or MACRO_CASE
```cpp
constexpr int kMaxSize = 100;
#define DEBUG_MODE 1
```

**Namespaces:** lowercase
```cpp
namespace graphics::rendering {}
```

## MEMORY

**Smart pointers required for ownership:**
```cpp
auto user = std::make_unique<User>();
auto shared = std::make_shared<Resource>();
```

**Raw pointers non-owning only, prefer references:**
```cpp
void process(const Data& data) {}    // Best
void process(const Data* data) {}    // Non-owning pointer OK
```

**RAII mandatory:**
```cpp
class Handler {
public:
    explicit Handler(const std::string& path) : m_file(fopen(path.c_str(), "r")) {}
    ~Handler() { if (m_file) fclose(m_file); }
    Handler(const Handler&) = delete;
    Handler(Handler&&) noexcept = default;
private:
    FILE* m_file;
};
```

## LANGUAGE FEATURES

**Always initialize:**
```cpp
int count = 0;
auto name = std::string("default");
auto users = std::vector<User>{};
```

**Const correctness:**
```cpp
class Store {
public:
    int getCount() const { return m_count; }
    void add(const Data& item) { m_data.push_back(item); }
private:
    std::vector<Data> m_data;
    int m_count = 0;
};
```

**enum class only:**
```cpp
enum class Status { Success, Failure };
Status s = Status::Success;
```

**using not typedef:**
```cpp
using UserList = std::vector<std::shared_ptr<User>>;
```

**explicit single-arg constructors:**
```cpp
explicit User(std::string name) : m_name(std::move(name)) {}
```

**Rule of Five - define or delete all:**
```cpp
~Resource() = default;
Resource(const Resource&) = delete;
Resource& operator=(const Resource&) = delete;
Resource(Resource&&) noexcept = default;
Resource& operator=(Resource&&) noexcept = default;
```

**override and final:**
```cpp
class Derived : public Base {
    void process() override {}
};
```

## HEADERS

**#pragma once:**
```cpp
#pragma once
#include <vector>
namespace project {
    class MyClass {};
}
```

**Include order:**
1. Corresponding header
2. Project headers
3. Third-party headers
4. Standard library headers

**Never using namespace in headers**

## PERFORMANCE

**Pass by const ref, return by value:**
```cpp
void process(const std::vector<int>& data) {}
std::vector<int> generate() { 
    std::vector<int> result;
    return result;  // RVO
}
```

**Move semantics:**
```cpp
void setName(std::string name) { m_name = std::move(name); }
```

**Reserve and emplace:**
```cpp
users.reserve(size);
users.emplace_back(name, id);
```

## ERROR HANDLING

**Exceptions for exceptional, optional for expected:**
```cpp
void parse(const std::string& path) {
    if (!exists(path)) throw std::runtime_error("File not found");
}

std::optional<User> find(int id) {
    return users.contains(id) ? std::optional(users[id]) : std::nullopt;
}
```

**Assertions for invariants:**
```cpp
void process(const int* data, size_t size) {
    assert(data != nullptr);
    assert(size > 0);
}
```

**noexcept when guaranteed:**
```cpp
void clear() noexcept { m_data.clear(); }
```

## FORMATTING

**K&R braces, 4-space indent:**
```cpp
void process() {
    if (condition) {
        doSomething();
    } else {
        doOther();
    }
}
```

**No line length limit**

**Spaces after keywords, around operators:**
```cpp
if (x > 0) {
    y = x + 1;
}
```

## PLATFORM CODE

**ALL platform code in Centlake Portable Runtime:**
```cpp
#include <CentlakeRuntime/Platform.h>
CentlakeRuntime::Platform::init();
```

**ONLY #ifdef for debug:**
```cpp
#ifdef _DEBUG
    validateData(data);
#endif
```

**NEVER #ifdef for platform detection in application code**

## DOCUMENTATION

**XML-style for public APIs:**
```cpp
/// <summary>Processes user data.</summary>
/// <param name="userId">User identifier.</param>
/// <returns>Processed data.</returns>
ProcessedData processUser(int userId);
```

**Comments explain WHY not WHAT:**
```cpp
// Cache miss rate exceeded threshold - switching to linear search
if (cacheMissRate > 0.8) {}
```

## QUICK CHECKLIST

Creating class?
- PascalCase name, #pragma once
- m_ prefix members, private with accessors
- explicit single-arg constructors
- Define or delete Rule of Five
- virtual destructor if base class

Managing resources?
- RAII pattern mandatory
- Smart pointers for ownership
- Move semantics for transfers

Handling errors?
- Exceptions for unexpected
- std::optional for "not found"
- assert for preconditions
- noexcept where guaranteed

Need platform code?
- Add to Centlake Portable Runtime
- NEVER #ifdef for platform in app
- Only #ifdef _DEBUG allowed

Optimizing?
- Pass large types by const ref
- Return by value (RVO)
- Reserve vector capacity
- emplace_back not push_back
- std::move for ownership transfer
- Mark methods const when possible
