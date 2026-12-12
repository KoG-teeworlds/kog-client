// Fuzz target: the JSON parser that every web response goes through (DDNet info, community lists, server lists,
// the master list and the update manifest). The tree is walked with the accessors the client uses.
#include <engine/shared/json.h>

#include <cstddef>
#include <cstdint>

namespace {
void Walk(const json_value *pValue, int Depth)
{
	if(pValue == nullptr || Depth > 64)
		return;
	switch(pValue->type)
	{
	case json_object:
		for(unsigned i = 0; i < pValue->u.object.length; i++)
		{
			json_object_get(pValue, pValue->u.object.values[i].name);
			Walk(pValue->u.object.values[i].value, Depth + 1);
		}
		break;
	case json_array:
		for(int i = 0; i < json_array_length(pValue); i++)
			Walk(json_array_get(pValue, i), Depth + 1);
		break;
	case json_string:
		json_string_get(pValue);
		break;
	case json_integer:
		json_int_get(pValue);
		break;
	default:
		break;
	}
}
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *pData, size_t Size)
{
	if(Size > 1024 * 1024)
		return 0;
	json_value *pRoot = JsonParse(reinterpret_cast<const json_char *>(pData), Size);
	if(pRoot != nullptr)
	{
		Walk(pRoot, 0);
		json_value_free(pRoot);
	}
	return 0;
}
