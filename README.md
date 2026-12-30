# LunarTelescope
C++23 library for embedding lua

## Basic Examples:

### Run Lua
Create a LT::LuaState and run lua
```c++
#include <LunarTelescope.h>
int main()
{
    LT::LuaState state;

    // Runs the code inside the file
    std::ignore = state.load_file("main.lua");
    // Returns a LuaReturn<LuaValue>(std::expect<LuaValue, std::string>)
    // With value(LuaValue) if the function suceeded
    // (LuaNil if it did not return anything)
    // And will be error(std::string) with the lua error msg if it failed

    // Runs the given string
    std::ignore = state.do_string("print('hello, world!')");
    // Same return as load_file
}
```

### Call Lua functions from C++
```lua
-- main.lua
function lua_func(name)
    print("hello " .. name .. "!")
end

function get_string()
    return "This string is from Lua"
end
```
```c++
// main.cpp
LT::LuaState state;
std::ignore = state.load_file("main.lua");

// Calls function and ignores any return value
std::ignore = state.call_func_no_ret("lua_func", std::string("Any Name"));

// Calls function and returns a LuaValue<T, std::string>
std::string luaString = state.call_func<std::string>("get_string").value();
// If the function fails, the return value will be error and have the lua eror message
// If the function returns a type invalid with the one passed as T
// It will also return as Error
```

### Call C++ from Lua
```c++
int greet(std::string name)
{
    std::cout << "Hello, " name << " !" << std::endl;
    return 56;
}

// Functions may have LT::LuaState* as their last parameter
void access_the_state(LT::LuaState* state)
{
    state->do_string("print(Called from a C++ func)");
}

int main()
{
    LT::LuaState state;
    state.register_func<greet>("greet");
    state.register_func<access_the_state>("access_the_state");
    std::ignore = state.load_file("main.lua");
}
```
```lua
-- main.lua
local from_cpp = greet("Some name")
access_the_state()
```

### Represent any Lua Value
LunarTelescope has LuaValue, a type safe union to represent any Lua value
```lua
function diff_returns(x)
    if x then
        return "This is a string"
    else
        return 156 -- This is a number
    end
end

function multi_returns()
    return "this is a string", 10 -- This is a number
end
```
```c++
// LuaValue use

// Create state, load file, etc...

LT::LuaValue lValue; // LT::LuaNil by default
value = 10; value = std::string("Hello"); // Can hold any lua value

// call_func_with_value takes a initializer_list of LuaValues intead of
// Direct C++ types
value = state.call_func_with_value("diff_returns", {false});

// value is now a lua_Integer
int vInt = value.copy<int>(); // Will copy the value, throws on failure

 // Copies the value, std::nullopt on failure
std::optional<int> opvInt = value.copy_or<int>();

// get_type will return an enum with the current type
LT::LuaValueTypes t = value.get_type();
// is_type returns true if the current value is compatible with T
std::ignore = value.is_type<int>();

value = state.call_func_with_value("multi_returns");
// value is now a LuaValueList(std::vector<LuaValue>)
```

### LuaObjects in C++
LunarTelescope has some classes representing lua objects, namely:
* LuaTable
* LuaFunction
* LuaUserData

Any instance of these classes will directly correlate to a reference to the object in lua, thus, leaking any of the above will essentially prevent Lua's garbage collector from clearing them
```c++
// Null reference
LT::LuaTable table;

// Created empty
table = state.new_table();
// retrieved from globals
table = state.get_global_variable<LT::LuaTable>("gTable").value()
// Retrieved from a function
table = state.call_func<LT::LuaTable>("get_table").value();

// get_field returns a LuaReturn<V, std::string>
std::ignore = table.get_field<std::string, std::string>("key");
table.set_field<std::string, int>("key", 10);
```

### C++ Classes in Lua
```c++
// Main.cpp
class Person
{
public:
    Person(std::string name, int age)
        : m_Name(name), m_Age(age) {}
    ~Person() noexcept = default;

    std::string to_string()
    {
        std::format("{} is {} years old!", m_Name, m_Age);
    }

    std::string get_name() { return m_Name; }
    void set_string(std::string name) { m_Name = std::move(name); }
    int get_age() { return m_Age; }
    void set_age(int age) { m_Age = age; }

    // static method/function to create object
    static LT::LuaUserdata create_person(std::string name, int age, LT::LuaState* state)
    {
        auto data = state->create_userdata<Person>();
        new (data.get<Person>()) Person(name, age);
        return std::move(data);
    }
    // Required method to destroy object
    void destroy() { this->~Person(); }

    // Static method that register the class as a metatable
    static LT::LuaMetaTableData register_class(LT::LuaState* state)
    {
        return LT::LuaMetaTableData("Person",
            state->create_method<&Person::destroy>(),
            {
            { "__tostring", state->create_method<&Person::to_string>() },

            { "get_name", state->create_method<&Person::get_name>() },
            { "set_name", state->create_method<&Person::set_name>() },

            { "get_age", state->create_method<&Person::get_age>() },
            { "set_age", state->create_method<&Person::set_age>() }
            });
    }

private:
    std::string m_Name;
    int m_Age = 0;
};

int main()
{
    LT::LuaState state;
	state.register_classes<Person>();
	state.register_func<Person::create_person>("create_person");

	std::ignore = state.load_file("classInLua.lua");
}
```
```lua
-- main.lua
local obj = create_person("You", 99)

print(obj)

obj:set_name("No Name")
obj:set_age(0)
print(obj)
```