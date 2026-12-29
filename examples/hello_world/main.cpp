#include <string>
#include <iostream>

#include <LunarTelescope.h>

std::string testing(std::string str, int a, float b)
{
	std::cout << str << a << b << std::endl;
	return "Testing complete";
}

void testing2(LT::LuaState* state)
{
	state->call_func_no_ret("lua_fun", 999);
	std::cout << "Called test2" << std::endl;
}

class Greet
{
public:
	Greet() = default;
	static LT::LuaUserData create(LT::LuaState* state) 
	{ 
		auto data = state->create_userdata<Greet>();
		auto* ptr = data.get<Greet>();
		new (ptr) Greet();
		return std::move(data);
	}
	~Greet()
	{
		std::cout << "Deleting " << Name << std::endl;
	}
	void destroy() { this->~Greet(); }

	void say_hi()
	{
		std::cout << Name << " says hi!" << std::endl;
	}

	static LT::LuaMetaTableData register_class(LT::LuaState* state)
	{
		return LT::LuaMetaTableData(std::string("Greet"),
			state->create_function<Greet::create>(), state->create_method<&Greet::destroy>(),
			{ { "say_hi", state->create_method<&Greet::say_hi>() } });
	}

	std::string Name = "Rafael";
};

int main()
{
	try 
	{
		LT::LuaState state;
		state.register_classes<Greet>();
		state.register_func<testing>("testing");
		state.register_func<testing2>("test2");
		std::ignore = state.load_file("helloWorld.lua");
		{
			auto table = state.get_global_variable<LT::LuaTable>("hello");
			std::cout << "G: " << *table->get_field<std::string, int>("hi") << std::endl;

			auto localTable = state.call_func<LT::LuaTable>("ret_table");
			std::cout << *localTable->get_field<std::string, std::string>("test") << std::endl;
			localTable->set_field(LT::LuaValue(std::string("test")), LT::LuaValue(std::string("Goodbye world!")));
			std::cout << "L: " << *localTable->get_field<std::string, std::string>("test") << std::endl;

			state.call_func_no_ret("use_table", *table, *localTable);
		}
		{
			LT::LuaValueList rets = state.call_func_with_value("multipl_ret").move_from<LT::LuaValueList>();
			std::cout << "0: " << rets[0].copy<int>() << " 1: " << rets[1].copy<std::string>() << " 2: " << rets[2].copy<bool>() << std::endl;
		}
		{
			LT::LuaFunction func = state.get_global_variable<LT::LuaFunction>("test2").value();
			std::ignore = func();
		}
		std::cout << *state.call_func<int>("lua_fun", 10) << std::endl;
	}
	catch (std::exception& e)
	{
		std::cerr << e.what() << std::endl;
		throw;
	}
}