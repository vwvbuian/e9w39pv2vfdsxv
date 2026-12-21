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
	Fd::FileConfig::ENCODE_FILE_PATH = tmp;
	auto norm = [](const std::string& raw) {
		std::string s = raw;
		size_t a = s.find_first_not_of(" \t\r\n");
		if (a == std::string::npos) return std::string();
		size_t b = s.find_last_not_of(" \t\r\n");
		s = s.substr(a, b - a + 1);
		for (char& ch : s) ch = (char)std::toupper((unsigned char)ch);
		return s;
	};
	// CONF and REFINER both address the CONF_PRE levels used by the Z-test.
	// Accept the historical shorthands (90/95/99/999), the CONF_PRE names
	// (N0..N9, N99, N999, NB, E0, E5, SE0, SE5) and numeric beta values.
	// NB (z=7) is the near-exact setting used to build the ground truth
	// together with post-hoc verification (see REPRODUCING.md).
	auto parse_conf = [&norm](const std::string& raw) {
		std::string s = norm(raw);
		if (s == "SE0") return CONF_PRE::SE0;
		if (s == "SE5") return CONF_PRE::SE5;
		if (s == "E0")  return CONF_PRE::E0;
		if (s == "E5")  return CONF_PRE::E5;
		if (s == "N0")  return CONF_PRE::N0;
		if (s == "N1")  return CONF_PRE::N1;
		if (s == "N2")  return CONF_PRE::N2;
		if (s == "N3")  return CONF_PRE::N3;
		if (s == "N4")  return CONF_PRE::N4;
		if (s == "N5")  return CONF_PRE::N5;
		if (s == "N6")  return CONF_PRE::N6;
		if (s == "N7")  return CONF_PRE::N7;
		if (s == "N8")  return CONF_PRE::N8;
		if (s == "N9")  return CONF_PRE::N9;
		if (s == "N99") return CONF_PRE::N99;
		if (s == "N999")return CONF_PRE::N999;
		if (s == "NB" || s == "1E-12" || s == "100" || s == "100%" || s == "INF") return CONF_PRE::NB;
		if (s == "80" || s == "0.2")    return CONF_PRE::E0;   // beta 0.2   (gamma 0.8)
		if (s == "85" || s == "0.15")   return CONF_PRE::E5;   // beta 0.15
		if (s == "90" || s == "0.1")    return CONF_PRE::N0;   // beta 0.1   (gamma 0.9)
		if (s == "95" || s == "0.05")   return CONF_PRE::N5;   // beta 0.05
		if (s == "99" || s == "0.01")   return CONF_PRE::N9;   // beta 0.01  (gamma 0.99)
		if (s == "999" || s == "0.001") return CONF_PRE::N99;  // beta 0.001 (paper default)
		if (s == "9999" || s == "0.0001") return CONF_PRE::N999;
		// also accept the decimal confidence shorthands of the legacy parser
		if (s == "0.99") return CONF_PRE::N9;
		if (s == "0.95") return CONF_PRE::N5;
		return CONF_PRE::N9;
	};
	tmp = configuration["CONF"];
	CONF_PRE conf = parse_conf(tmp);
	Fd::InductorConfig::SIGNIFICANCE = uint32_t(conf);
	// Non-AFD Refiner trigger threshold.
	tmp = configuration["REFINER"];
	std::string snorm = norm(tmp);
	if (snorm == "OFF" || snorm == "NONE" || snorm == "FALSE" || snorm == "NO" || snorm == "0") {
		Fd::InductorConfig::REFINER_ENABLED = false;
	} else {
		CONF_PRE refiner_param = parse_conf(tmp);
		Fd::InductorConfig::REFINER_BOUND = uint32_t(refiner_param);
	}
	Fd::InductorConfig::THRESHOLD = configuration["THRESHOLD"];
	c.err_bound_ = Fd::InductorConfig::THRESHOLD;
	// Optional experiment overrides (kept backward compatible with old configs).
	auto read_u64 = [](const nlohmann::json& v) -> uint64_t {
		if (v.is_number_unsigned()) return v.get<uint64_t>();
		if (v.is_number_integer()) return (uint64_t)v.get<int64_t>();
		if (v.is_number_float()) return (uint64_t)v.get<double>();
		if (v.is_boolean()) return v.get<bool>() ? 1 : 0;
		if (v.is_string()) { std::string s = v.get<std::string>(); if (s.empty()) return 0; return std::stoull(s); }
		return 0;
	};
	auto read_bool = [&norm](const nlohmann::json& v) -> bool {
		if (v.is_boolean()) return v.get<bool>();
		if (v.is_number_integer()) return v.get<int64_t>() != 0;
		if (v.is_string()) {
			std::string s = norm(v.get<std::string>());
			return !(s == "FALSE" || s == "OFF" || s == "NO" || s == "0" || s == "");
		}
		return true;
	};
	if (configuration.contains("SEED")) Fd::SamplerConfig::SEED = read_u64(configuration["SEED"]);
	if (configuration.contains("FIXED_SAMPLE")) Fd::SamplerConfig::FIXED_SAMPLE = read_u64(configuration["FIXED_SAMPLE"]);

	if (configuration.contains("DUMP_MAXIMAL_NON_AFD")) Fd::InductorConfig::DUMP_MAXIMAL_NON_AFD = read_bool(configuration["DUMP_MAXIMAL_NON_AFD"]);
	if (configuration.contains("MAX_COLS")) Fd::FileConfig::MAX_COLS = (uint32_t)read_u64(configuration["MAX_COLS"]);
	if (configuration.contains("MAX_ROWS")) Fd::FileConfig::MAX_ROWS = (uint32_t)read_u64(configuration["MAX_ROWS"]);
	if (configuration.contains("COLUMN_NAMES_FILE")) Fd::FileConfig::COLUMN_NAMES_FILE = configuration["COLUMN_NAMES_FILE"].get<std::string>();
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
	if (Fd::FileConfig::MAX_COLS > 0 || Fd::FileConfig::MAX_ROWS > 0)
		pre.truncate_rel(Fd::FileConfig::MAX_COLS, Fd::FileConfig::MAX_ROWS);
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
	if (!Fd::FileConfig::COLUMN_NAMES_FILE.empty()) cols = Colreader(Fd::FileConfig::COLUMN_NAMES_FILE);
	std::remove(rel_file.c_str());
	std::remove(out_file.c_str());
	std::ofstream statistics(out_file, std::ios::app);
	json_style_fileout(rel_file, prel, &c, merge_minimal, ratio_bitskvs, true, cols);
	if (Fd::InductorConfig::DUMP_MAXIMAL_NON_AFD) {
		std::unordered_map<Fd::bs, Fd::bs> merge_non_afd;
		for (uint32_t i = 0; i < c.attri_size_; ++i) {
			for (auto& nb : rel.maximal_afd_and_auc[i].candi) merge_non_afd[nb].set(i);
		}
		nlohmann::ordered_json arr = nlohmann::json::array();
		for (auto& p : merge_non_afd) {
			nlohmann::ordered_json obj;
			obj["lhs"] = nlohmann::json::array();
			obj["rhs"] = nlohmann::json::array();
			for (uint32_t i = 0; i < c.attri_size_; ++i) if (p.first[i]) obj["lhs"].push_back(i);
			for (uint32_t i = 0; i < c.attri_size_; ++i) if (p.second[i]) obj["rhs"].push_back(i);
			arr.push_back(obj);
		}
		std::ofstream non_afd_file(file_name + "_maximal_non_afd.json");
		non_afd_file << arr.dump();
	}


	statistics << "column_size:" << c.attri_size_ << ",rec_size:" << c.rec_size_ << "\n\n";
	statistics << "agr_size:" << ratio_bitskvs.size() << ",sample_size:" << sample_size << "\n\n";
	statistics << "minimal_afd_size:" << afd_size << ",maximal_non_afd_size:" << non_afd_size << "\n\n";
	statistics << pre + gaga << pre << gaga << "\n\n";
}