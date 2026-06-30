#include <unordered_set>
#include <stdio.h>
#include <stdlib.h>
#include <fstream>
#include <map>
#include <numeric>
#include <sstream>
#include <math.h>
#include <algorithm>
#include <filesystem>
#include "PreProcessor.h"
#include "json.hpp"
void configuration_read(std::string configure, Fd::Context& c) {
	nlohmann::json configuration;
	std::ifstream ifs(configure);
	ifs >> configuration;
	Fd::FileConfig::FILE_NAME = configuration["FILE_NAME"];
	std::string tmp;
	tmp = configuration["BRACKET"];
	Fd::FileConfig::BRACKET = tmp[0];
	tmp = configuration["SPLIT"];
	Fd::FileConfig::SPLIT = tmp[0];
	tmp = configuration["HAS_HEAD"];
	Fd::FileConfig::HASHEAD = tmp[0] == 'T' || tmp[0] == 't';
	tmp = configuration["NULL_EQ_NULL"];
	Fd::PluginConfig::NULL_RECOGNIZE = !(tmp[0] == 'T' || tmp[0] == 't');
	Fd::FileConfig::ENCODE = true;
	tmp = configuration["ENCODE_FILE_PATH"];
	Fd::FileConfig::ENCODE_FILE_PATH = tmp;
	for (auto& null_str : configuration["WHICH_IS_NULL"]) {
		c.plugin_->null_str.push_back(null_str);
	}
}
int main(int argc, char* argv[]) {
	std::string configure_file = "";
	if (argc == 1) {
		std::cout << "no configure file, use -f xxx.json set file_path\n";
		exit(0);
	}
	else {
		std::vector<std::string> args(argv, argv + argc);
		for (uint32_t i = 1; i < argc; ++i) {
			if (args[i] == "-f" && i + 1 < args.size()) {
				configure_file = argv[i + 1];
			};
		}
		if (configure_file == "") {
			exit(0);
		}
	}
	Fd::Plugin p;
	Fd::Context c(&p, 0, 0, false, 0.01);
	configuration_read(configure_file, c);
	Fd::PreProcessor pre(&c);
	pre.preprocess_faster(Fd::FileConfig::FILE_NAME, Fd::FileConfig::HASHEAD, Fd::FileConfig::SPLIT, Fd::FileConfig::BRACKET);
}