#include <LunarTelescope.h>

#include <iostream>

class Person
{
public:
	Person(std::string name, int age)
		: m_Name(std::move(name)), m_Age(age) {}
	~Person() = default;

	void destroy() { this->~Person(); }

	std::string get_name() { return m_Name; }
	void set_name(std::string name) { m_Name = std::move(name); }

	int get_age() { return m_Age; }
	void set_age(int age) { m_Age = age; }

	// To be called as __tostring metamethod
	std::string to_string() { return std::format("{} is {} years old", m_Name, m_Age); }

	static LT::LuaUserData create_person(std::string name, int age, LT::LuaState* state)
	{
		auto data = state->create_userdata<Person>();
		new (data.get<Person>()) Person(name, age);
		return std::move(data);
	}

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

	auto result = state.load_file("classInLua.lua");

	if (!result.has_value()) // I.E. has error
	{
		std::cerr << result.error() << std::endl;
	}
}