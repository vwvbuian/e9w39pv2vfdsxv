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
Fd::PliClass* getPli(Fd::PreProcessor::PreProcessrel& prel, Fd::bs bits) {
	Fd::PliClass* rel = nullptr;
	uint32_t cnt = 0;
	for (uint32_t i = 0; i < prel.attri_size; ++i) {
		if (cnt != 0 && bits[i]) {
			auto tmp = Fd::PointMulti()(rel, i, prel);
			if (cnt != 1)delete rel;
			rel = tmp;
			cnt++;
		}
		if (cnt == 0 && bits[i]) {
			rel = &prel.plis[i];
			cnt++;
		}
	}
	return rel;
}
void configuration_read(std::string configure,Fd::Context& c) {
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
	Fd::FileConfig::ENCODE = true;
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
	c.err_bound_ = Fd::InductorConfig::THRESHOLD;
	c.plugin_->null_str.clear();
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
			if (args[i] == "-f"&& i+1 < args.size()) {
				configure_file = argv[i+1];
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
	auto out_file = file_name + statistics_suffix + "_row" + std::to_string(prel.rec_size) + "col" + std::to_string(prel.attri_size) + txt_sufix;
	
	Fd::PointMulti().init(prel);
	Mergable_bits single_rel;
	uint64_t afd_size = 0;
	uint64_t non_afd_size = 0;
	HyperAFD gaga(&c);
	gaga.execute(prel, SAMPLE_TYPE::RANDOM);
	AfdValidateRel& rel = gaga.rel;
	auto& ratio_bitskvs = gaga.ratio_bitskvs;
	uint32_t sample_size = gaga.truly_sample_size;
	for (uint32_t i = 0; i < c.attri_size_; i++) {
		non_afd_size += rel.maximal_afd_and_auc[i].candi.size();
		afd_size += rel.minimal_afd_and_auc[i].candi.size();
	}

	std::unordered_map<Fd::bs, Fd::bs> merge_minimal;
	for (uint32_t i = 0; i < c.attri_size_ + 1; ++i) {
		for (auto& fd : rel.minimal_afd_and_auc[i].candi) {
			merge_minimal[fd].set(i);
		}
	}
	std::vector<std::string> cols;
	std::remove(rel_file.c_str());
	std::remove(out_file.c_str());
	std::ofstream statistics(out_file, std::ios::app);
	json_style_fileout(rel_file, prel, &c, merge_minimal, ratio_bitskvs, true, cols);


	statistics << "column_size:" << c.attri_size_ << ",rec_size:" << c.rec_size_ << "\n\n";
	statistics << "agr_size:" << ratio_bitskvs.size() << ",sample_size:" << sample_size << "\n\n";
	statistics << "minimal_afd_size:" << afd_size << ",maximal_non_afd_size:" << non_afd_size << "\n\n";
	statistics << pre + gaga << pre << gaga << "\n\n";
}