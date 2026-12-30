-- Function to be retrieved as a global value
function LuaFunction(name)
	print("Hello " .. name)
end

GlobalTable = {}
GlobalTable["name"] = "Rafael";

function ReturnsTable()
	local lTable = {}
	lTable.hi = "Test"
	return lTable
end
