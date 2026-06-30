#pragma once
#include <immintrin.h>
#include <variant>
#include <deque>
#include "PreProcessor.h"
namespace Fd {
	using namespace FdCommon;
	template <class T>
	struct linearhash {
		T* lhs;
		PreProcessor::PreProcessrel* prel;
		uint32_t operator()(uint32_t rec_id)const {
			uint32_t hash = 0;
			for (auto& litr : *lhs) {
				hash ^= std::hash<uint32_t>{}(prel->get_rec(rec_id, litr)) + 0x9e3779b9 + (hash << 6) + (hash >> 2);
			}
			return hash;
		}
	};
	template <class T>
	struct linearequal {
		T* lhs;
		PreProcessor::PreProcessrel* prel;
		bool operator()(uint32_t rec_a, uint32_t rec_b) const {
			for (auto& litr : *lhs) {
				if (prel->get_rec(rec_a, litr) != prel->get_rec(rec_b, litr))return false;
			}
			return true;
		}
	};
	struct match {
		bs operator()(PreProcessor::PreProcessrel& rel, uint32_t rid1, uint32_t rid2, bool getdiff) {
			bs bit = 0;
			//不同为0，同为1
			if (getdiff) {
				for (uint32_t i = 0; i < rel.attri_size; ++i) {
					if (rel.get_rec(rid1, i) != rel.get_rec(rid2, i)) {
						bit.set(i);
					}
				}
			}
			else {
				for (uint32_t i = 0; i < rel.attri_size; ++i) {
					if (rel.get_rec(rid1, i) == rel.get_rec(rid2, i)) {
						bit.set(i);
					}
				}
			}
			return bit;
		}
	};
	struct CntMap {
		std::vector<bool> has;
		std::vector<uint32_t> v;
		std::vector<uint32_t> which;
		void resize(uint32_t si) {
			has.resize(si << 1, false);
			v.resize(si);
		}
		void reset() {
			std::fill(has.begin(), has.end(), false);
			which.clear();
		}
		uint32_t getV(uint32_t si) {
			return v[si];
		}
		bool insert(uint32_t si, uint32_t rec) {
			if (!has[si << 1]) {
				has[si << 1] = true;
				v[si] = rec;
				return false;
			}
			if (!has[(si << 1) | 1]) {
				has[(si << 1) | 1] = true;
				which.push_back(si);
				return true;
			}
			return true;
		}
	};
	struct PointMulti {
		//需要保证B是原始Pli，可以通过预处理的表获取到，对A细分，因为A是小的
		void init(Fd::PreProcessor::PreProcessrel& prel) {
			uint32_t maxids = 0;
			for (auto& mm : prel.max_ids)maxids = std::max(maxids, mm);
			global_S().resize(maxids+1);
		}
		PliClass* operator()(PliClass* A,Fd::bs B,PreProcessor::PreProcessrel& prel,bool _) {
			if (B.none())return A;
			PliClass* rel = new PliClass();
			uint32_t global_s_next_id = 0;
			auto v = std::vector<uint32_t>();
			for (uint32_t i = 0; i < prel.attri_size; ++i) {
				if (B[i])v.push_back(i);
			}
			rel->max_cnt_ = 0;
			auto map = std::unordered_map<uint32_t, uint32_t, linearhash<std::vector<uint32_t>>, linearequal<std::vector<uint32_t>>>
				(20, linearhash<std::vector<uint32_t>>{ &v, & prel }, linearequal<std::vector<uint32_t>>{ &v, & prel });
			auto S = std::vector<std::vector<uint32_t>>(A->max_cnt_+1,std::vector<uint32_t>());
			for(auto& scope: A->scopes_) {
				map.clear();
				global_s_next_id = 0;
				for (uint32_t i = scope.first; i < scope.second; ++i) {
					auto& rec_id = A->origin_vec_[i];
					auto rel = map.insert({ rec_id, global_s_next_id});
					if (rel.second) {//成功插入，下一次取下一个global_S的vec
						global_s_next_id++;
					}
					S[rel.first->second].push_back(rec_id);
				}
				for (uint32_t i = 0; i < global_s_next_id; ++i) {
					if (S[i].size()>1) {
						rel->max_cnt_ = std::max(rel->max_cnt_, uint32_t(S[i].size()));
						rel->scopes_.push_back({ rel->origin_vec_.size(),0 });
						rel->origin_vec_.insert(rel->origin_vec_.end(), S[i].begin(), S[i].end());
						rel->scopes_.back().second = rel->origin_vec_.size();
					}
					S[i].clear();
				}
			}
			return rel;
		}
		PliClass* operator()(const PliClass* A, uint32_t Battri, PreProcessor::PreProcessrel& prel) {
			auto rel = new PliClass();
			//std::vector<std::vector<uint32_t>>S;
			CntMap map_;
			map_.resize(prel.max_ids[Battri] + 1);//shadow
			rel->max_cnt_ = 0;
			rel->origin_vec_.reserve(A->origin_vec_.size());
			rel->scopes_.reserve(A->scopes_.size());
			auto S = std::vector<std::vector<uint32_t>>(prel.max_ids[Battri] + 1, std::vector<uint32_t>());
			for (auto& scope : A->scopes_) {
				for (uint32_t i = scope.first; i < scope.second; ++i) {
					auto& rec = A->origin_vec_[i];
					auto Bcluster = prel.get_rec(rec, Battri);
					if (map_.insert(Bcluster, rec)) {
						S[Bcluster].push_back(rec);
					}
				}
				uint32_t i = 0;
				uint32_t origin_size = rel->cluster_num();
				rel->scopes_.resize(origin_size + map_.which.size());
				for (auto& entry : map_.which) {
					rel->max_cnt_ = std::max(rel->max_cnt_, 1 + uint32_t(S[entry].size()));
					rel->scopes_[i + origin_size].first = rel->origin_vec_.size();
					rel->origin_vec_.insert(rel->origin_vec_.end(), S[entry].begin(), S[entry].end());
					rel->origin_vec_.push_back(map_.getV(entry));
					rel->scopes_[i + origin_size].second = rel->origin_vec_.size();
					i++;
					S[entry].clear();
				}
				map_.reset();
			}
			return rel;
		}
		std::vector<std::vector<uint32_t>>& global_S() {
			static std::vector<std::vector<uint32_t>> global_S;
			return global_S;
		}
		PliClass* operator()(PliClass* A, PliClass* B) {
			auto rel = new PliClass();
			//B永远是小的
			if (B->reapeated_cnt() > A->reapeated_cnt())std::swap(A, B);
			std::unordered_map<uint32_t, uint32_t>umap;//看情况，如果之后要换再改成constmap
			if (B->reapeated_cnt() == 0) { return rel; }
			uint32_t cnt = 0;
			for (auto& scope : B->scopes_) {
				for (uint32_t i = scope.first; i < scope.second; ++i) {
					umap[B->origin_vec_[i]] = cnt;
				}
				cnt++;
			}
			ConstSet set_;
			set_.resize(cnt);
			for (auto& scope : A->scopes_) {
				for (uint32_t i = scope.first; i < scope.second; ++i) {
					auto rec = A->origin_vec_[i];
					auto Bcluster = umap.find(rec);
					if (Bcluster != umap.end()) {
						global_S()[Bcluster->second].push_back(rec);
						set_.insert(Bcluster->second);
					}
				}
				for (auto& entry : set_.which) {
					if (global_S()[entry].size() <= 1) { global_S()[entry].clear(); continue; }
					rel->max_cnt_ = std::max(rel->max_cnt_, uint32_t(global_S()[entry].size()));
					rel->scopes_.push_back({ rel->origin_vec_.size(),0 });
					rel->origin_vec_.insert(rel->origin_vec_.end(), global_S()[entry].begin(), global_S()[entry].end());
					global_S()[entry].clear();
					rel->scopes_.back().second = rel->origin_vec_.size();
				}
				set_.reset();
			}
			return rel;
		}
	};
}