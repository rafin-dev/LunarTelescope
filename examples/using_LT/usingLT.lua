print("Started Lua Section")

function get_name()
	io.write("Type your name: ")
	return io.read()
end

local name = get_name()

age = nil
while not (math.type(age) == "integer") do
	io.write("Type your age: ")
	age = tonumber(io.read())
end

greet(name, age) -- Using a C++ Function

print("Ended Lua Section")