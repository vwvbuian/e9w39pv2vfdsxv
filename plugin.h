#pragma once
#include <vector>
#include "FdCommon.h"
namespace FdCommon{
	class Plugin {
	public:
		Plugin() {
			null_str.push_back("?");
			null_str.push_back("");
			null_str.push_back(" ");
			null_str.push_back("NA");
			null_str.push_back("N/A");
			null_str.push_back("Unknown");
			null_str.push_back("None");
			null_str.push_back("NULL");
		}
		std::vector<std::string> null_str;
		std::vector<std::unordered_set<uint32_t>> which_is_null;
	}; 
}