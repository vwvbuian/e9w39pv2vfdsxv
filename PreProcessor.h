#pragma once
#include "plugin.h"
#include "FdCommon.h"
#include <map>
#include <sstream>
#include <iostream>
#include <algorithm>
#include <fstream>
#include <random>
#include <cassert>
#include <cstring>
namespace Fd {
	using namespace FdCommon;
	class PreProcessor :virtual public ProcessorAbstract {
	public:
		struct PreProcessrel {
		public:
			std::vector<PliClass> plis;
			std::vector<uint32_t> max_ids;
			std::vector<uint32_t> encode_recs;
			uint32_t attri_size;
			uint32_t pad_attri_size;
			uint32_t rec_size;
			const uint32_t& get_rec(uint32_t rec_idx, uint32_t attri_idx) {
				return encode_recs[rec_idx * pad_attri_size + attri_idx];
			}
			void set_rec(uint32_t rec_idx, uint32_t attri_idx, uint32_t val) {
				encode_recs[rec_idx * pad_attri_size + attri_idx] = val;
			}
			friend std::ofstream& operator<<(std::ofstream& os, const PreProcessrel& p) {
				for (uint32_t i = 0; i < p.rec_size; i++) {
					for (uint32_t j = 0; j < p.attri_size; ++j) {
						os << p.encode_recs[i * p.pad_attri_size + j];
						if (j != p.attri_size - 1) { os << ','; }
					}
					os << '\n';
				}
				return os;
			}
		};
	private:
		PreProcessrel rel;
		bool is_rec(std::string& s, char bracket, char trans, char split) {
			if (trans == ' ' && bracket == ' ')return true;
			if (s.empty())return true;
			//uint32_t cnt = 0; for (auto& ch : s)if (ch == bracket)cnt++;
			if (bracket != ' ' && s.front() == bracket) {
				uint32_t b_size = 0;
				for (auto& ch : s) {
					if (ch == bracket) {
						b_size++;
					}
				}
				if (b_size % 2 == 0 && s.back() == bracket) {
					s.pop_back(); s.erase(s.begin());
					return true;
				}
				else {
					return false;
				}
			}
			return true;
		}
		bool is_null(const char* word) {
			auto& kk = context_->plugin_->null_str;
			for (const auto& s : kk) if (s == word) return true;
			return false;
		}
	public:
		PreProcessor(Context* context) :ProcessorAbstract("PreProcessor", context) {}
		PreProcessrel& getrel() {
			return rel;
		}
		// Restrict the relation to the first max_cols attributes and/or the first
		// max_rows records (0/all = no limit). Used by the scalability experiments
		// (Fig. 9) to take prefixes of a dataset without rewriting CSV files.
		void truncate_rel(uint32_t max_cols, uint32_t max_rows) {
			if (max_cols > 0 && max_cols < rel.attri_size) {
				rel.attri_size = max_cols;
				rel.plis.resize(max_cols);
				rel.max_ids.resize(max_cols);
			}
			if (max_rows > 0 && max_rows < rel.rec_size) {
				for (uint32_t k = 0; k < rel.attri_size; ++k) {
					auto& pli = rel.plis[k];
					std::vector<uint32_t> new_origin;
					std::vector<std::pair<uint32_t, uint32_t>> new_scopes;
					new_origin.reserve(pli.origin_vec_.size());
					for (auto& sc : pli.scopes_) {
						uint32_t begin = (uint32_t)new_origin.size();
						for (uint32_t p = sc.first; p < sc.second; ++p) {
							uint32_t rec = pli.origin_vec_[p];
							if (rec < max_rows) new_origin.push_back(rec);
						}
						if ((uint32_t)new_origin.size() > begin)
							new_scopes.push_back({ begin, (uint32_t)new_origin.size() });
					}
					pli.origin_vec_.swap(new_origin);
					pli.scopes_.swap(new_scopes);
					uint32_t max_cnt = 0;
					for (auto& sc : pli.scopes_) max_cnt = std::max(max_cnt, sc.second - sc.first);
					pli.max_cnt_ = max_cnt;
				}
				rel.rec_size = max_rows;
				context_->rec_size_ = max_rows;
			}
			context_->attri_size_ = rel.attri_size;
			context_->rec_size_ = rel.rec_size;
		}
		void preprocess_faster(std::string file_name, bool has_head, char split = ',', char bracket = '"', char trans = ' ') {
			std::vector<char> file_buffer(1024 * 1024);
			std::ifstream ifs;
			ifs.rdbuf()->pubsetbuf(file_buffer.data(), file_buffer.size());
			ifs.open(file_name);

			if (!ifs.is_open()) {
				printf("fail to open file\n");
				return;
			}
			std::vector<std::vector<char>> atoms;
			std::vector<std::vector<std::pair<uint32_t, uint32_t>>> cells;
			auto be = clock();
			{
				std::string line;
				std::string word;
				std::string tmp;
				std::istringstream sin;
				uint32_t j = 0;
				bool hasinit = false;
				if (has_head)std::getline(ifs, line);
				while (std::getline(ifs, line)) {
					if (!line.empty() && line.back() == '\r') {
						line.pop_back();
					}
					sin.clear();
					sin.str(line);
					uint32_t i = 0;
					while (std::getline(sin, word, split)) {
						while (!is_rec(word, bracket, trans, split)) {
							if (std::getline(sin, tmp, split)) {
								word += split;
								word += tmp;
							}
							else {
								std::getline(ifs, line);
								word += '\n';
								sin.clear();
								sin.str(line);
								std::getline(sin, tmp, split);
								word += tmp;
							}
						}
						if (!hasinit) {
							atoms.push_back(std::vector<char>());
							atoms.back().reserve(10000);
							cells.push_back(std::vector<std::pair<uint32_t, uint32_t>>());
							cells.back().reserve(10000);
						}
						uint32_t off = (uint32_t)atoms[i].size();
						atoms[i].insert(atoms[i].end(), word.begin(), word.end());
						atoms[i].push_back('\0');
						cells[i].emplace_back(off, j);
						i++;
					}
					if (!line.empty() && line.back() == split) {
						word = "";
						if (!hasinit) {
							atoms.push_back(std::vector<char>());
							atoms.back().reserve(10000);
							cells.push_back(std::vector<std::pair<uint32_t, uint32_t>>());
							cells.back().reserve(10000);
						}
						uint32_t off = (uint32_t)atoms[i].size();
						atoms[i].insert(atoms[i].end(), word.begin(), word.end());
						atoms[i].push_back('\0');
						cells[i].emplace_back(off, j);
						i++;
					}
					if (hasinit && i != rel.attri_size) {
						printf("error para config in preprocess\n");
					}
					rel.pad_attri_size = rel.attri_size = i;
					j++;
					if ((j % uint32_t(1e5)) == 0)printf("\rline:%d", j);
					hasinit = true;
					//if (j == 1e6)break;
				}
				rel.rec_size = j;
				rel.max_ids.resize(rel.attri_size, 0);
			}
			rel.plis.resize(rel.attri_size);
			rel.encode_recs.resize(rel.attri_size * rel.rec_size);
			for (uint32_t k = 0; k < rel.attri_size; ++k) {
				auto& cur_atoms = atoms[k];
				auto& cur_cells = cells[k];
				auto& cur_plis = rel.plis[k];
				uint32_t& cur_max_attr_rid = rel.max_ids[k];
				std::sort(cur_cells.begin(), cur_cells.end(), [&cur_atoms](const std::pair<uint32_t, uint32_t>& p1, const std::pair<uint32_t, uint32_t>& p2) {
					return std::strcmp(&cur_atoms[p1.first], &cur_atoms[p2.first]) > 0;
					});
				const char* pre_str = &cur_atoms[cur_cells[0].first];
				cur_plis.scopes_.push_back({ cur_plis.origin_vec_.size(),0 });
				//encoding and build pli
				for (auto& [off, rind] : cur_cells) {
					const char* word = &cur_atoms[off];
					bool null_word = is_null(word);
					if (null_word && Fd::PluginConfig::NULL_RECOGNIZE) {
						assert(cur_max_attr_rid < UINT_FAST32_MAX);
						cur_max_attr_rid++;
					}
					else {
						if (std::strcmp(word, pre_str) != 0) {
							if (cur_plis.origin_vec_.size() - cur_plis.scopes_.back().first == 1) {
								cur_plis.origin_vec_.pop_back();
							}
							else {
								cur_plis.scopes_.back().second = cur_plis.origin_vec_.size();
								cur_plis.max_cnt_ = std::max(cur_plis.max_cnt_, cur_plis.scopes_.back().second - cur_plis.scopes_.back().first);
								cur_plis.scopes_.emplace_back(cur_plis.origin_vec_.size(), 0);
							}
							cur_max_attr_rid++;
							pre_str = word;
						}
						cur_plis.origin_vec_.push_back(rind);
					}
					rel.set_rec(rind, k, cur_max_attr_rid);
				}
				if (cur_plis.scopes_.back().second == 0) {
					if (cur_plis.origin_vec_.size() - cur_plis.scopes_.back().first <= 1) {
						if (!cur_plis.origin_vec_.empty())cur_plis.origin_vec_.pop_back();
						cur_plis.scopes_.pop_back();
					}
					else {
						cur_plis.scopes_.back().second = cur_plis.origin_vec_.size();
						cur_plis.max_cnt_ = std::max(cur_plis.max_cnt_, cur_plis.scopes_.back().second - cur_plis.scopes_.back().first);
					}
				}
				if (cur_plis.scopes_.empty()) {
					cur_plis.scopes_.push_back({ 0,0 });
				}
				std::vector<char>().swap(cur_atoms);
				std::vector<std::pair<uint32_t, uint32_t>>().swap(cur_cells);
			}
			timecnter_[get_name()] += double(clock() - be) / CLOCKS_PER_SEC;
			context_->attri_size_ = rel.attri_size;
			context_->rec_size_ = rel.rec_size;
			std::cout << "attri_size:" << rel.attri_size << "\n";
			std::cout << "rec_size:" << rel.rec_size << "\n";

			if (FdCommon::FileConfig::ENCODE) {
				std::cout << "encode_out\n";
				std::ofstream ofs(FdCommon::FileConfig::ENCODE_FILE_PATH);
				for (uint32_t i = 0; i < rel.rec_size; ++i) {
					for (uint32_t j = 0; j < rel.attri_size; ++j) {
						ofs << rel.get_rec(i, j);
						if (j != rel.attri_size - 1) {
							ofs << ",";
						}
					}
					ofs << "\n";
				}
			}
		}
	};
}
