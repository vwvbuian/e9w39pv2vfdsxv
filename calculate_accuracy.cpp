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
		if (s == "80" || s == "0.2")    return CONF_PRE::E0;
		if (s == "85" || s == "0.15")   return CONF_PRE::E5;
		if (s == "90" || s == "0.1")    return CONF_PRE::N0;
		if (s == "95" || s == "0.05")   return CONF_PRE::N5;
		if (s == "99" || s == "0.01")   return CONF_PRE::N9;
		if (s == "999" || s == "0.001") return CONF_PRE::N99;
		if (s == "9999" || s == "0.0001") return CONF_PRE::N999;
		if (s == "0.99") return CONF_PRE::N9;
		if (s == "0.95") return CONF_PRE::N5;
		return CONF_PRE::N9;
	};
	tmp = configuration["CONF"];
	CONF_PRE conf = parse_conf(tmp);
	Fd::InductorConfig::SIGNIFICANCE = uint32_t(conf);
	// Non-AFD Refiner trigger threshold.
	tmp = configuration["REFINER"];
	CONF_PRE refiner_param = parse_conf(tmp);
	Fd::InductorConfig::REFINER_BOUND = uint32_t(refiner_param);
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
	// ��ȡ�����ļ�
	std::ifstream inFile(filename);
	if (!inFile) {
		std::cerr << "cann't open file"<< filename << std::endl;
		return;
	}

	std::string content((std::istreambuf_iterator<char>(inFile)),
		std::istreambuf_iterator<char>());
	inFile.close();

	// ִ���滻
	size_t pos = 0;
	while ((pos = content.find(target, pos)) != std::string::npos) {
		content.replace(pos, target.length(), replacement);
		pos += replacement.length();
	}

	// д���ļ�
	std::ofstream outFile(filename);
	outFile << content;
	outFile.close();
}
// Exact error of X -> rhs computed directly from the PLIs of the encoded
// relation.  Building the PLI from scratch for each candidate avoids the
// shared PliManager cache (which was designed for the search loop, not for
// bulk verification of thousands of candidates).
double exact_error(Fd::PreProcessor::PreProcessrel& prel, Fd::bs lhs, uint32_t rhs, uint32_t attri_size) {
	if (rhs >= attri_size) return 0.0;
	const double tot = (double)prel.rec_size * (prel.rec_size - 1) / 2.0;
	if (tot <= 0) return 0.0;
	if (lhs[rhs]) return 0.0;
	Fd::PliClass* cur = nullptr;
	bool owned = false;
	for (uint32_t i = 0; i < attri_size; ++i) {
		if (!lhs[i]) continue;
		if (cur == nullptr) { cur = &prel.plis[i]; }
		else {
			auto nxt = Fd::PointMulti()(cur, i, prel);
			if (owned) delete cur;
			cur = nxt; owned = true;
		}
	}
	if (cur == nullptr)
		return 1.0 - (double)prel.plis[rhs].get_max_agr_size() / tot;
	auto both = Fd::PointMulti()(cur, rhs, prel);
	double err = (double)(cur->get_max_agr_size() - both->get_max_agr_size()) / tot;
	delete both;
	if (owned) delete cur;
	return err;
}
int main(int argc, char* argv[]) {

	std::string configure_file = "";
	std::string verify_afd_path = "";
	std::string verify_non_afd_path = "";
	if (argc == 1) {
		std::cout << "no configure file, use -f xxx.json set file_path\n";
		exit(0);
	}
	else {
		std::vector<std::string> args(argv, argv + argc);
		for (uint32_t i = 1; i < argc; ++i) {
			if (args[i] == "-f" && i + 1 < args.size()) {
				configure_file = argv[i + 1];
				++i;
			}
			else if (args[i] == "--verify-afd" && i + 1 < args.size()) {
				verify_afd_path = argv[i + 1];
				++i;
			}
			else if (args[i] == "--verify-non-afd" && i + 1 < args.size()) {
				verify_non_afd_path = argv[i + 1];
				++i;
			}
		};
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
	if (!verify_afd_path.empty()) {
		auto afds = read_from_json(verify_afd_path, c.attri_size_);
		uint64_t total = 0, valid_minimal = 0, overfit = 0, unfit = 0;
		for (uint32_t rhs = 0; rhs < c.attri_size_; ++rhs) {
			for (auto& fd : afds[rhs]) {
				total++;
				if (exact_error(prel, fd.lhs, rhs, c.attri_size_) >= c.err_bound_ - 1e-12) {
					unfit++;
					if (unfit <= 10) std::cout << "  NOT a valid AFD: rhs=" << rhs << "\n";
					continue;
				}
				bool non_minimal = false;
				for (uint32_t i = 0; i < c.attri_size_; ++i) {
					if (!fd.lhs[i]) continue;
					auto sub = fd.lhs; sub.reset(i);
					if (exact_error(prel, sub, rhs, c.attri_size_) < c.err_bound_ - 1e-12) { non_minimal = true; break; }
				}
				if (non_minimal) overfit++; else valid_minimal++;
			}
		}
		std::cout << "AFD verification (" << verify_afd_path << "): total=" << total
			<< " valid_minimal=" << valid_minimal << " non_minimal(overfit)=" << overfit
			<< " invalid(unfit)=" << unfit << std::endl;
		return (overfit == 0 && unfit == 0) ? 0 : 1;
	}
	if (!verify_non_afd_path.empty()) {
		auto non_afds = read_from_json(verify_non_afd_path, c.attri_size_);
		uint64_t total = 0, bad = 0;
		for (uint32_t rhs = 0; rhs < c.attri_size_; ++rhs) {
			for (auto& nb : non_afds[rhs]) {
				total++;
				double err = exact_error(prel, nb.lhs, rhs, c.attri_size_);
				if (err < c.err_bound_ - 1e-12) {
					bad++;
					if (bad <= 10) std::cout << "  NOT a maximal non-AFD: rhs=" << rhs << " exact_err=" << err << "\n";
				}
			}
		}
		std::cout << "Maximal non-AFD verification (" << verify_non_afd_path << "): total=" << total
			<< " true_non_afd=" << (total - bad) << " falsely_non_afd=" << bad << std::endl;
		return bad == 0 ? 0 : 1;
	}
	replaceInFile(Fd::FileConfig::SOTA_OUTFILE_PATH,"column","");
	replaceInFile(Fd::FileConfig::SOTA_OUTFILE_PATH, " ", "");
	replaceInFile(Fd::FileConfig::SOTA_OUTFILE_PATH, ",scr=NaN", "");
	cmp_with_pyro_not_really(prel,Fd::FileConfig::SOTA_OUTFILE_PATH,Fd::FileConfig::HYPERAFD_OUTFILE_PATH, file_name + mega_suffix + "_accuracy"+ "_row" + std::to_string(prel.rec_size) + "col" + std::to_string(prel.attri_size) + txt_sufix, &c);
}