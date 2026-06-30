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
#include "exhaustive_search.h"
#include <iostream>
#include <fstream>
#include <string>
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
	Fd::FileConfig::ENCODE = false;
	tmp = configuration["ENCODE_FILE_PATH"];
	Fd::FileConfig::ENCODE_FILE_PATH = tmp[0];
	tmp = configuration["CONF"];
	CONF_PRE conf = CONF_PRE::N9;
	if (tmp.size() >= 2 && tmp[0] == '9') {
		if (tmp[1] == '5')conf = CONF_PRE::N5;
		if (tmp[1] == '0')conf = CONF_PRE::N0;
		if (tmp[1] == '9') {
			if (tmp.size() > 2)conf = CONF_PRE::N99;
			else conf = CONF_PRE::N9;
		}
	}
	Fd::InductorConfig::SIGNIFICANCE = uint32_t(conf);
	tmp = configuration["SAFTEY_NET"];
	CONF_PRE saftey_net_param = CONF_PRE::N9;
	if (tmp.size() >= 2 && tmp[0] == '9') {
		if (tmp[1] == '5')saftey_net_param = CONF_PRE::N5;
		if (tmp[1] == '0')saftey_net_param = CONF_PRE::N0;
		if (tmp[1] == '9') {
			if (tmp.size() > 2)saftey_net_param = CONF_PRE::N99;
			else saftey_net_param = CONF_PRE::N9;
		}
	}
	Fd::InductorConfig::SAFTEYNET_BOUND = uint32_t(saftey_net_param);
	Fd::InductorConfig::THRESHOLD = configuration["THRESHOLD"];
	Fd::FileConfig::SOTA_OUTFILE_PATH = configuration["SOTA_OUTFILE_PATH"];
	Fd::FileConfig::HYPERAFD_OUTFILE_PATH = configuration["HYPERAFD_OUTFILE_PATH"];


	c.err_bound_ = Fd::InductorConfig::THRESHOLD;
	for (auto& null_str : configuration["WHICH_IS_NULL"]) {
		c.plugin_->null_str.push_back(null_str);
	}
}
void replaceInFile(const std::string& filename,
	const std::string& target,
	const std::string& replacement) {
	// 读取整个文件
	std::ifstream inFile(filename);
	if (!inFile) {
		std::cerr << "cann't open file"<< filename << std::endl;
		return;
	}

	std::string content((std::istreambuf_iterator<char>(inFile)),
		std::istreambuf_iterator<char>());
	inFile.close();

	// 执行替换
	size_t pos = 0;
	while ((pos = content.find(target, pos)) != std::string::npos) {
		content.replace(pos, target.length(), replacement);
		pos += replacement.length();
	}

	// 写回文件
	std::ofstream outFile(filename);
	outFile << content;
	outFile.close();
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
	std::string err_suffix = "_err_" + std::to_string(c.err_bound_);
	std::string mega_suffix = "_hyperafd";
	std::string filtered_suffix = "_filtered";
	std::string json_suffix = ".json";
	std::string statistics_suffix = "_stati";
	std::string txt_sufix = ".txt";
	std::string csv_suffix = ".csv";

	configuration_read(configure_file, c);
	Fd::PreProcessor pre(&c);
	pre.preprocess_faster(Fd::FileConfig::FILE_NAME, Fd::FileConfig::HASHEAD, Fd::FileConfig::SPLIT, Fd::FileConfig::BRACKET);
	auto& prel = pre.getrel();
	auto file_name = std::filesystem::path(Fd::FileConfig::FILE_NAME).filename().stem().string();
	auto rel_file = file_name + mega_suffix + json_suffix;
	auto out_file = file_name + statistics_suffix + "row" + std::to_string(prel.rec_size) + "col" + std::to_string(prel.attri_size) + txt_sufix;

	Fd::PointMulti().init(prel);
	replaceInFile(Fd::FileConfig::SOTA_OUTFILE_PATH,"column","");
	replaceInFile(Fd::FileConfig::SOTA_OUTFILE_PATH, " ", "");
	replaceInFile(Fd::FileConfig::SOTA_OUTFILE_PATH, ",scr=NaN", "");
	cmp_with_pyro_not_really(prel,Fd::FileConfig::SOTA_OUTFILE_PATH,Fd::FileConfig::HYPERAFD_OUTFILE_PATH, file_name + mega_suffix + "_accuracy"+ "_row" + std::to_string(prel.rec_size) + "col" + std::to_string(prel.attri_size) + txt_sufix, &c);
}