local usrdt = Greet.new()
usrdt:say_hi()

print(testing("Test", 52, 89.6))
print(10)
io.write("Type your name: ")
local name = io.read()
print("Hello, " .. name .. "!")

function lua_fun(x)
	print("WOWIE " .. x)
	return 100
end

function ret_table()
	local tat = {}
	tat["test"] = "Hello, World"
	return tat
end

test2()

hello = {}
hello.hi = 52

function use_table(gTable, lTable)
	print("global: " .. gTable.hi)
	print("local: " .. lTable.test)
end

function multipl_ret()
	return 10, "Test", false
end