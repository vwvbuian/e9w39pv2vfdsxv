#pragma once
#include "json.hpp"
#include "exhaustive_search_helper.h"
#include "sampler.h"
#include <future>
#include <chrono>
enum SAMPLE_TYPE {
	FULL,
	RANDOM,
};
struct caculate_dif {
	uint32_t wholefit;
	uint32_t overfit;
	uint32_t unfit;
	uint32_t notfit_lower;
	uint32_t notfit_higher;
	std::vector<std::pair<Fd::bs,Fd::bs>> diff;
};
caculate_dif jaccard_dis(
	std::vector<Fd::bs>& s1,
	std::vector<Fd::bs>& s2,
	double bound) {
	uint64_t s1_size = s1.size(), s2_size = s2.size(); caculate_dif rel{ 0,0,0,0 };
	//剔除完全一致的值
	{
		std::vector<Fd::bs> dst_vec;
		std::unordered_set<Fd::bs> ss;
		for (auto& s : s1)ss.insert(s);
		for (auto& d : s2) {
			auto itr = ss.find(d);
			if (itr == ss.end()) {
				dst_vec.push_back(d);
			}
			else {
				ss.erase(itr);
				rel.wholefit++;
			}
		}
		s2 = std::move(dst_vec);
		s1 = std::vector<Fd::bs>(ss.begin(), ss.end());
	}
	//计算jaccard_dis
	{
		for (auto& s : s1) {
			bool has_check = false;
			Fd::bs store_d;
			uint64_t min_cnt = s.count();
			for (auto& d : s2) {
				uint64_t and_rel = (s ^ d).count();
				if (and_rel < min_cnt) {
					store_d = d;
				}
				if (!has_check&&(d&s)==d) {//d is true,
					rel.overfit++;
					has_check = true;
				}
				else if (!has_check&&(d&s)==s) {
					rel.unfit++;
					has_check = true;
				}
			}
			if (!has_check) {
				rel.notfit_higher++;
			}

			rel.diff.push_back({ s,store_d });
		}
	}
	return rel;
}
struct AfdValidateRel {
	std::vector<Mergable_bits> minimal_afd_and_auc;
	std::vector<Mergable_bits> maximal_afd_and_auc;
};
class SignBound{
	std::pair<double, double> bound[2];
public:
	enum SIGN {
		SIGN_BIG,
		SIGN_SMALL,
		CANTGET
	};
	std::pair<double, double>& get_bound(bool sign_sample){
		if (sign_sample)return bound[0];
		else return bound[1];
	}
	SIGN get_if_sign(double val) {
		if (val < bound[1].first)return SIGN_SMALL;
		else if (val > bound[0].second)return SIGN_BIG;
		else return CANTGET;
	}
};
class HyperAFD:public Fd::ProcessorAbstract {
private:
	struct TreeNode {
		Fd::bs lhs;
		Fd::bs rhs;
		std::pair<uint32_t, uint32_t> cnt_id;
		Fd::PliClass* pli;
		TreeNode() { pli = nullptr; cnt_id = { 0,0 };}
	};
private:
	VecMem<double> global_rel_vm, tmp_vm;
	std::vector<MultiCandidate>candidates;
	std::vector<Mergable_bits> search_over_bits;
	std::vector<std::vector<double>> err;
	std::vector<std::vector<uint32_t>> toValidYind;
	std::vector<std::pair<Fd::bs, Fd::bs>> container;//store all significant big

	std::unordered_map<Fd::bs, uint64_t>bitskvs;

	std::shared_mutex mtx;

	uint64_t not_sign_size = 0;
	uint64_t sample_size_bound = 0;
	SignBound sign_bound;
	std::vector<TreeNode> to_check_fds;
	
	Fd::Context* c;
	Fd::RandomSampler Rsampler;
public:
	uint64_t truly_sample_size;
	std::vector<std::pair<Fd::bs, double>>ratio_bitskvs;
	AfdValidateRel rel;

	CONF_PRE ubound = CONF_PRE(FdCommon::InductorConfig::SAFTEYNET_BOUND);
	HyperAFD(Fd::Context*c_): c(c_),ProcessorAbstract("",c), Rsampler(c) {
		candidates.resize(c->attri_size_ + 2);
		err = std::vector<std::vector<double>>(c->attri_size_ + 3, std::vector<double>(c->attri_size_ + 1, 0));
		double min_bound = c->err_bound_;
		sample_size_bound = sign_sample_size(min_bound, min_bound * 0.001, CONF_PRE::N9);
		toValidYind.resize(c->attri_size_ + 2);
		search_over_bits.resize(c->attri_size_ + 2);
		rel.maximal_afd_and_auc.resize(c->attri_size_ + 1);
		rel.minimal_afd_and_auc.resize(c->attri_size_ + 1);
	}
	void exhaustive_search_inner(
		Fd::bs X,
		std::vector<Mergable_bits>& search_over_bits,
		std::vector<Candidate>& candidates,
		std::vector<std::pair<Fd::bs,double>>& to_check,
		double err,
		uint32_t attri_ind,
		uint32_t cur_level
	) {
		auto& cur_search_over = search_over_bits[cur_level];
		auto& next_search_over = search_over_bits[cur_level + 1];
		auto& cur_candi = candidates[cur_level];
		auto& next_candi = candidates[cur_level + 1];
		cur_candi.sort_merge(X);
		cur_candi.sort_err();
		cur_search_over.sort_merge(X);
		for (auto& maxibits : cur_search_over.candi) {
			cur_candi.clip_by_bs(maxibits);
		}
		while (!cur_candi.empty()) {
			auto next = cur_candi.pop_front();
			double next_err = err;
			cur_candi.generate_next_candi_and_clip(next.first, next_candi, next_err);
			bool notsign = false; bool signbig = false;
			auto sign_rel = sign_bound.get_if_sign(next_err);
			if (sign_rel == SignBound::SIGN_BIG)signbig = true;//显著大于
			if (sign_rel != SignBound::SIGN_BIG && sign_rel != SignBound::SIGN_SMALL) {//进入非确界
				notsign = true;
			}
			if (notsign) {
				to_check.push_back({ next.first,next_err });
			}
			if (signbig) {
				rel.maximal_afd_and_auc[attri_ind].candi.push_back(next.first);
				next_candi.clear();
				cur_search_over.candi.push_back(next.first);
				continue;
			}
			next_search_over.candi.insert(next_search_over.candi.end(), cur_search_over.candi.begin(), cur_search_over.candi.end());
			exhaustive_search_inner(
				next.first, search_over_bits, candidates, to_check, next_err, attri_ind, cur_level + 1);
			cur_search_over.candi.push_back(next.first);
			next_search_over.clear();
			next_candi.clear();
		}
	}
	std::vector<std::pair<Fd::bs,double>> search_task(Fd::bs X, uint32_t attri_ind) {
		std::vector<Mergable_bits> search_over_bits; search_over_bits.resize(c->attri_size_ + 2);
		std::vector<Candidate>candidates; candidates.resize(c->attri_size_ + 2);
		for (auto& bits : bitskvs) {
			if (!bits.first[attri_ind])candidates[0].candi.push_back({ bits.first,(double)bits.second / truly_sample_size });
		}
		std::vector<std::pair<Fd::bs, double>> rel;
		exhaustive_search_inner(X, search_over_bits, candidates, rel, 0, attri_ind, 0);
		return rel;
	}
	void exhaustive_search_auc_afd_inner(
		Fd::bs X,
		Fd::bs toValidY,
		uint32_t cur_level,
		uint32_t cur_nid
	) {
		/*
		* 如果我们所有上面的都是显著小于，并且当前解是显著大于
		* 那么我们的maximal搜索完毕，需要验证的就是酱
		*/
		if (toValidY.none())
			return;
		auto& cur_search_over = search_over_bits[cur_level];
		auto& next_search_over = search_over_bits[cur_level + 1];
		auto& cur_candi = candidates[cur_level];
		auto& next_candi = candidates[cur_level + 1];
		auto& cur_Yind = toValidYind[cur_level];
		auto& next_Yind = toValidYind[cur_level + 1];
		auto& cur_err = err[cur_level];
		auto& next_err = err[cur_level + 1];
		
		//auto& test_tmp_err = err[cur_level + 2];
		cur_candi.sort_merge(X, cur_Yind, tmp_vm);
		cur_candi.sort_err(cur_Yind, tmp_vm);
		cur_search_over.sort_merge(X);
		for (auto& maxibits : cur_search_over.candi) {
			cur_candi.clip_by_bs(maxibits);
		}
		while (!cur_candi.empty()) {
			uint32_t next_nid = cur_nid;
			tmp_vm.new_ver();
			//auto& next = cur_candi.pop_front();
			MultiCandidate::CandiUnit next;// = nullptr;
			next = cur_candi.pop_front();
			//auto& next = *next_ptr;
			std::copy(cur_err.begin(), cur_err.end(), next_err.begin());
			cur_candi.generate_next_candi_and_clip(c->attri_size_, next.candibs, next_candi, next_err, cur_Yind, tmp_vm);
			//Fd::bs over_notsign, lower_notsign, validY;
			Fd::bs notsign,validY;
			for (auto& ind : cur_Yind) {
				auto sign_rel = sign_bound.get_if_sign(next_err[ind]);
				if (sign_rel == SignBound::SIGN_BIG)validY.set(ind);//显著大于
				if (sign_rel != SignBound::SIGN_BIG && sign_rel != SignBound::SIGN_SMALL) {//进入非确界
					//not_sign_val.push_back(next_err[ind]);
					notsign.set(ind);
				}
			}
			if (notsign.any()) {
				//not_sign_container.push_back(search_tree.push_sub(cur_node_id));
				if (to_check_fds.size() % 15000 == 0)std::cout <<"to_check:" << to_check_fds.size() << "\n";

				to_check_fds.push_back(TreeNode());
				auto& node = to_check_fds.back();
				auto cnt_id = global_rel_vm.alloc(c->attri_size_ + 1);
				for (uint32_t i = 0; i < c->attri_size_ + 1; ++i)global_rel_vm.ind_val(i, cnt_id) = next_err[i];
				node.lhs = next.candibs;
				node.rhs = notsign;
				node.cnt_id = cnt_id;
			}
			if (validY.any()) {
				if (container.size() % 15000 == 0)std::cout<<"con:" << container.size() << "\n";
				container.push_back({ next.candibs , (~next.candibs) & validY });
			}
			Fd::bs ok_Y = validY;
			Fd::bs next_toValidY = toValidY & (~ok_Y);
			if (next_toValidY.none() || next_candi.empty()) {
				//not_sign_bottom_container.push_back(search_tree.push_sub(cur_node_id));
				next_candi.clear();
				cur_search_over.candi.push_back(next.candibs);
				tmp_vm.delete_ver();
				//cur_candi.clip_by_bs(next.candibs);
				continue;
			}

			for (auto& ind : cur_Yind) {
				if (!ok_Y[ind]) {
					next_Yind.push_back(ind);
				}
			}
			next_search_over.candi.insert(next_search_over.candi.end(), cur_search_over.candi.begin(), cur_search_over.candi.end());
			exhaustive_search_auc_afd_inner(
				next.candibs, next_toValidY, cur_level + 1, next_nid);
			cur_search_over.candi.push_back(next.candibs);
			next_search_over.clear();
			next_Yind.clear();
			next_candi.clear();
			tmp_vm.delete_ver();
			//cur_candi.clip_by_bs(next.candibs);
			}
	}
	uint64_t get_bitskvs(SAMPLE_TYPE t,Fd::PreProcessor::PreProcessrel& prel,uint64_t sample_size) {
		switch (t) {
		case FULL: {
			Fd::FullSampler sampler(c);
			sampler.sample(prel);
			bitskvs = std::move(sampler.rel.bitskvs);
			sample_size = c->get_tot_agr_size();
			break;
		}
		case RANDOM: {
			double min_bound = c->err_bound_;
			//sample_size = sign_sample_size(min_bound, min_bound * 0.001, CONF::NF);
			sample_size = Rsampler.__sample(prel, sample_size, true);
			bitskvs = std::move(Rsampler.rel.bitskvs);
			break;
		}
		}
		return sample_size;
	}
	std::vector<double> validate_rhs_parallel(
		Fd::PreProcessor::PreProcessrel& prel,
		Fd::PliClass* lhs_pli,
		Fd::bs rhs
	) {
		//Fd::bs rel;
		std::vector<uint32_t> toValid_rhss;
		std::vector<double>rhs_err(c->attri_size_ + 1, 0);
		std::vector<std::unordered_map<uint32_t, uint64_t>>rhs_map(c->attri_size_);
		uint32_t rhs_i = 0;
		for (; rhs_i < c->attri_size_; ++rhs_i) {
			if (rhs[rhs_i]) {
				toValid_rhss.push_back(rhs_i);
			}
		}
		if (rhs[rhs_i]) {
			rhs_err[rhs_i] = (double)lhs_pli->get_max_agr_size() / c->get_tot_agr_size();
		}
		//当小于peak_err时，直接消除
		if (!toValid_rhss.empty() && (double)lhs_pli->get_max_agr_size() / c->get_tot_agr_size() >= unknown_peak_bound(truly_sample_size, c->err_bound_, ubound)) {
			for (auto& rhs_i : toValid_rhss) {
				rhs_err[rhs_i] = 0;
			}
			for (auto& lhs_scope : lhs_pli->scopes_) {
				if (toValid_rhss.empty())break;
				for (auto& rhs_i : toValid_rhss) {
					rhs_map[rhs_i].clear();
				}
				for (uint32_t rec_i = lhs_scope.first; rec_i < lhs_scope.second; rec_i++) {
					for (auto& rhs_i : toValid_rhss) {
						rhs_map[rhs_i][prel.get_rec(lhs_pli->origin_vec_[rec_i], rhs_i)]++;
					}
				}
				for (auto rhs_itr = toValid_rhss.begin(); rhs_itr != toValid_rhss.end();) {
					uint64_t scope_size = lhs_scope.second - lhs_scope.first;
					bool is_over_bound = false;
					for (auto& rhs_scope : rhs_map[*rhs_itr]) {
						rhs_err[*rhs_itr] += (double)(rhs_scope.second * (scope_size - rhs_scope.second)) / c->get_tot_agr_size();
						if (rhs_err[*rhs_itr] >= c->err_bound_) {
							//rel.set(*rhs_itr);
							is_over_bound = true;
							break;
						}
						scope_size -= rhs_scope.second;
					}
					if (!is_over_bound) {
						rhs_itr++;
					}
					else {
						rhs_itr = toValid_rhss.erase(rhs_itr);
					}
				}
			}
		}
		return rhs_err;
	}
	void safety_net_inner(
		Fd::bs bits,
		Fd::bs V,
		Fd::PreProcessor::PreProcessrel& prel,
		Fd::PliClass* base_pli,
		//PliManager& mgr,
		uint32_t rhs_i,
		std::vector<Fd::bs>& rel
	) {
		bool enter = false;
		if (!V.none())
			for (uint32_t i = 0; i < c->attri_size_; ++i) {
				if (V[i]) {
					V.reset(i);
					bits.set(i);
					/*if (auto x = mgr.get(bits)) {
						base_pli = x;
					}
					else {*/
					auto newpli = Fd::PointMulti()(base_pli, i, prel);
						//mgr.cache_pli(bits, base_pli);
					//}
					Fd::bs rhs; rhs.set(rhs_i);
					auto rhs_err = validate_rhs_parallel(prel, newpli, rhs);
					if (rhs_i != c->attri_size_ && rhs_err[rhs_i] >= c->err_bound_){
						safety_net_inner(bits, V, prel, newpli, rhs_i, rel);
						enter = true;
					}
					delete newpli;
					bits.reset(i);
				}
			}
		if (!enter)rel.push_back(bits);//不需要关注是否实际上是一个最大的，只要是这个peak下最大的就行，最后会削减的
	}
	void extendAFDs(
		std::vector<Fd::bs>& validated_peak,
		SimpleHitFind& finder,
		std::vector<Fd::bs>& to_check,
		std::vector<Fd::bs>& next_to_check,
		Fd::bs up) {
		next_to_check.clear();
		finder.find_cov(validated_peak, up);
		for (auto& np : finder.rel) {
			for (auto& tc : to_check) {
				Fd::bs orpeak = tc | np;
				if ((orpeak & up) == orpeak) {
					next_to_check.push_back(orpeak);
				}
			}
		}
		std::sort(next_to_check.begin(), next_to_check.end(), [](Fd::bs b1, Fd::bs b2) {
			return b1.count() > b2.count();
			});
		if (next_to_check.front() == up) { next_to_check.erase(next_to_check.begin()); }
		to_check.swap(next_to_check);
	}
	Fd::PliClass* get_base_pli(
		Fd::PreProcessor::PreProcessrel& prel,
		std::pair <Fd::bs, Fd::bs> pbits,
		Fd::PliClass* base_pli,
		PliManager& mgr,
		uint32_t rhs) {
		Fd::PliClass* rel = nullptr;
		for (uint32_t j = 0; j < c->attri_size_; ++j) {
			bool notfind = true;
			for (uint32_t i = 0; i < c->attri_size_; ++i) {
				if (pbits.first[i] && !pbits.second[i]) {
					pbits.second.set(i);
					if (auto x = mgr.get(pbits.second)) {
						base_pli = x;
						notfind = false;
						break;
					}
					pbits.second.reset(i);
				}
			}
			if (notfind)break;
		}
		rel = base_pli;
		Fd::bs base_bits = pbits.second;
		if (rhs != c->attri_size_&&(double)base_pli->get_max_agr_size() / c->get_tot_agr_size() >= c->err_bound_) {
			Fd::PliClass* rhs_pli = Fd::PointMulti()(rel, rhs,prel);
			if ((double)(base_pli->get_max_agr_size() - rhs_pli->get_max_agr_size()) / c->get_tot_agr_size() >= c->err_bound_) {
				for (uint32_t i = 0; i < c->attri_size_; ++i) {
					if (pbits.first[i] && !base_bits[i]) {
						base_bits.set(i);
						rel = Fd::PointMulti()(rel, rhs, prel);
						auto origin_rhs_pli = rhs_pli;
						rhs_pli = Fd::PointMulti()(rhs_pli, rhs, prel);
						delete origin_rhs_pli;
						if ((double)(base_pli->get_max_agr_size() - rhs_pli->get_max_agr_size()) / c->get_tot_agr_size() < c->err_bound_) {
							break;
						}
					}
				}
			}
			delete rhs_pli;
		}
		if (base_bits == pbits.first)return rel;
		else return nullptr;
	}
	void safety_net_task(
		Mergable_bits& unknown_peak,
		Fd::PreProcessor::PreProcessrel& prel,
		PliManager& mgr,
		uint32_t rhs_i) {
		Fd::bs R = Fd::bs().set();
		SimpleHitFind finder; finder.init(c->attri_size_);
		std::vector<Fd::bs> has_checked_unknown_peaks;
		Fd::bs rhs; rhs.set(rhs_i);
		rel.maximal_afd_and_auc[rhs_i].shrink_bits_by_sup();
		finder.find_cov(rel.maximal_afd_and_auc[rhs_i].candi, R);
		std::vector<Fd::bs> to_check_bits_sub = finder.rel;
		std::sort(unknown_peak.candi.begin(), unknown_peak.candi.end(), [](auto& b1, auto& b2) {
			return b1.count() < b2.count();
			});
		std::vector<Fd::bs> new_peak;
		std::vector<Fd::bs> to_check_bits;//to_check_bits
		std::vector<Fd::bs> to_check_bits_transbits;//
		for (auto& up : unknown_peak.candi) {
			to_check_bits.clear();
			for (auto& ub : to_check_bits_sub) {
				if (((ub & up) == ub)) {
					to_check_bits.push_back(ub);
				}
			}
			extendAFDs(has_checked_unknown_peaks, finder, to_check_bits, to_check_bits_transbits, up);
			
			while (!to_check_bits.empty()) {
				auto b = to_check_bits.back(); to_check_bits.pop_back();
				
				mtx.lock_shared();
				auto nearest = mgr.get_nearest_pli(b);
				mtx.unlock_shared();
				auto b_pli = Fd::PointMulti()(nearest.second,b & (~nearest.first),prel,true);
				
				mtx.lock();
				mgr.cache_pli(b, b_pli);
				mtx.unlock();
				
				auto rhs_err = validate_rhs_parallel(prel, b_pli, rhs);
				if (rhs_i != c->attri_size_ && rhs_err[rhs_i] > c->err_bound_) {
					safety_net_inner(b, up & ~b, prel, b_pli, rhs_i, new_peak);//此处new_peak至少包含b	
					extendAFDs(new_peak, finder, to_check_bits, to_check_bits_transbits, up);
				}
			}
			while (!new_peak.empty()) {
				rel.maximal_afd_and_auc[rhs_i].candi.push_back(new_peak.back());
				new_peak.pop_back();
			}
			has_checked_unknown_peaks.push_back(up);
		}
	}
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
	
	std::pair<std::vector<double>,Fd::PliClass*> validation_task(Fd::PreProcessor::PreProcessrel& prel,Fd::bs lhs,Fd::bs rhs,Fd::bs sub_bits,Fd::PliClass* sub_pli){
		Fd::PliClass* base_pli;
		if (sub_pli)base_pli = Fd::PointMulti()(sub_pli,lhs&(~sub_bits),prel,true);
		else base_pli = getPli(prel, lhs);
		return { validate_rhs_parallel(prel, base_pli, rhs),base_pli };
	}
	void exact_caculate_(Fd::PreProcessor::PreProcessrel& prel){
		
		PliManager mgr(c); mgr.init(prel);
		std::vector<Mergable_bits> unknown_peak(c->attri_size_ + 1);
		double peak_errY = unknown_peak_bound(truly_sample_size, c->err_bound_, ubound);
		std::sort(to_check_fds.begin(), to_check_fds.end(), [](const TreeNode& t1, const TreeNode& t2) {
			return t1.lhs.count() < t2.lhs.count();
			});
		std::vector<std::pair<Fd::bs, Fd::PliClass*>> sub_pli(to_check_fds.size(), { 0,nullptr });
		std::cout << "to_caculate_size:" << to_check_fds.size() << "\n";
#ifdef PARALLEL_VALIDATION
		{
			std::vector<std::pair<uint32_t,std::future<std::pair<std::vector<double>, Fd::PliClass*>>>>futures_with_id;
			const uint32_t WINDOWS_SIZE = std::thread::hardware_concurrency();

			uint32_t start_id = 0;
			for (uint32_t i = 0; i < c->attri_size_; ++i) {
				uint32_t end_id = start_id;
				for (; end_id < to_check_fds.size(); ++end_id) {
					auto& cur_node = to_check_fds[end_id];
					if (cur_node.lhs.count() != i)break;
				}
				uint32_t j = start_id;
				//init
				for (; j < end_id && futures_with_id.size() < WINDOWS_SIZE; ++j) {
					auto& task_node = to_check_fds[j];
					if (task_node.rhs.none())continue;
					auto& sub = sub_pli[j];
					futures_with_id.push_back({ j, std::async(std::launch::async, [this, &prel, &task_node, &sub] {
						return validation_task(prel, task_node.lhs, task_node.rhs, sub.first, sub.second);
					}) });
				}
				bool has_finished = false;
				while (j<end_id || !has_finished) {
					has_finished = true;
					for (auto& fut : futures_with_id) {
						if (fut.second.valid() && fut.second.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
							auto& cur_node = to_check_fds[fut.first];
							auto [rhs_err, base_pli] = fut.second.get();
							uint32_t node_id = fut.first;
							//重载任务
							{
								if (j < end_id) {
									auto& task_node = to_check_fds[j];
									auto& sub = sub_pli[j];
										fut = { j, std::async(std::launch::async, [this, &prel, &task_node, &sub] {
								return validation_task(prel, task_node.lhs, task_node.rhs, sub.first, sub.second); }) };
									j++;
								}
							}
							//后处理
							for (uint32_t ind = 0; ind < c->attri_size_ + 1; ++ind) {
								if (cur_node.rhs[ind]) {
									if (ind == c->attri_size_ && rhs_err[ind] >= c->sup_bound_
										|| ind != c->attri_size_ && rhs_err[ind] >= c->err_bound_) {
										rel.maximal_afd_and_auc[ind].candi.push_back(cur_node.lhs);
									}
								}
							}
							Fd::bs to_eliminate_bits;
							for (uint32_t ind = 0; ind < c->attri_size_; ++ind) {
								if (cur_node.rhs[ind]) {
									if (ind != c->attri_size_) {
										if (rhs_err[ind] < peak_errY) {
											to_eliminate_bits.set(ind);
										}
										if (rhs_err[ind] < c->err_bound_ && rhs_err[ind] >= peak_errY) {
											unknown_peak[ind].candi.push_back(cur_node.lhs);
										}
									}
									else if (ind == c->attri_size_) {
										if (rhs_err[ind] < peak_supY) {
											to_eliminate_bits.set(ind);
										}
										if (rhs_err[ind] < c->sup_bound_ && rhs_err[ind] >= peak_supY) {
											unknown_peak[ind].candi.push_back(cur_node.lhs);
										}
									}
								}
							}
							for (uint32_t k = node_id + 1; k < to_check_fds.size(); ++k) {
								if ((cur_node.lhs & to_check_fds[k].lhs) == cur_node.lhs) {
									to_check_fds[k].rhs &= ~to_eliminate_bits;
									if (!sub_pli[k].second || sub_pli[k].second->reapeated_cnt() > base_pli->reapeated_cnt()) {
										sub_pli[k] = { cur_node.lhs ,base_pli };
									}
								}
							}
							mgr.cache_pli(cur_node.lhs, base_pli);
						}
						else {
							has_finished = has_finished && !fut.second.valid();
						}
					}
				}
				futures_with_id.clear();//层次完成，clear
				start_id = end_id;
			}
		}
#ifdef SOLVE_UNKNOWN
		/*for (uint32_t i = 0; i < c->attri_size_; ++i) {
			safety_net_task(unknown_peak[i],prel,mgr,i);
		}*/
		{
			std::cout << "solve unknown peak\n";
			std::vector<std::future<void>> futures;
			for (uint32_t rhs_i = 0; rhs_i < c->attri_size_; ++rhs_i) {
				futures.push_back(std::async(std::launch::async, [this, &mgr, &unknown_peak, &prel, rhs_i] {
					safety_net_task(unknown_peak[rhs_i], prel, mgr, rhs_i);
					}));
			}
			for (auto& fut : futures) {
				fut.get();
			}
		}
#endif
#else
		for (uint32_t i = 0; i < to_check_fds.size(); ++i) {
			if (i % 100 == 0)std::cout << i << "\r";
			auto& cur_node = to_check_fds[i];
			if (cur_node.rhs.none())continue;
			Fd::PliClass* base_pli = nullptr;
			if (sub_pli[i].second == nullptr)
				base_pli = getPli(prel, cur_node.lhs);//测试慢了多少
				//base_pli = mgr.get_or_create(cur_node.lhs);
			else {
				Fd::bs cur_bs = sub_pli[i].first;
				base_pli = Fd::PointMulti()(sub_pli[i].second, cur_node.lhs & ~cur_bs, prel, true);
				mgr.cache_pli(cur_bs, base_pli);
			}
			Fd::bs validrhs_bits;
			//validate_rhs(prel, base_pli, cur_node.rhs);
			auto rhs_err = validate_rhs_parallel(prel, base_pli, cur_node.rhs);
			for (uint32_t i = 0; i < c->attri_size_ + 1; ++i) {
				if (cur_node.rhs[i]) {
					if (i != c->attri_size_ && rhs_err[i] >= c->err_bound_) {
						rel.maximal_afd_and_auc[i].candi.push_back(cur_node.lhs);
					}
				}
			}
			/*for (auto& ind : Valid_rhss) {
				validrhs_bits.set(ind);
				rel.maximal_afd_and_auc[ind].candi.push_back(cur_node.lhs);
			}*/
			Fd::bs to_eliminate_bits;
			for (uint32_t ind = 0; ind < c->attri_size_;++ind) {
				if (cur_node.rhs[ind]) {
					if (ind != c->attri_size_) {
						if (rhs_err[ind] < peak_errY) {
							to_eliminate_bits.set(ind);
						}
						if (rhs_err[ind] < c->err_bound_ && rhs_err[ind] >= peak_errY) {
							unknown_peak[ind].candi.push_back(cur_node.lhs);
						}
					}
				}
			}
			//去除所有父集rhs
			cur_node.rhs &= ~to_eliminate_bits;//for unknown check
			for (uint32_t j = i + 1; j < to_check_fds.size(); ++j) {
				if ((cur_node.lhs & to_check_fds[j].lhs) == cur_node.lhs) {
					
					to_check_fds[j].rhs &= ~to_eliminate_bits;
					
					if (!sub_pli[j].second || sub_pli[j].second->reapeated_cnt() > base_pli->reapeated_cnt()) {
						sub_pli[j] = { cur_node.lhs ,base_pli };
					}
				}
			}
		}
#ifdef SOLVE_UNKNOWN
		for (uint32_t rhs_i = 0; rhs_i < c->attri_size_; ++rhs_i) {
			safety_net_task(unknown_peak[rhs_i],prel,mgr,rhs_i);
		}
#endif
#endif
		//safety_net(unknown_peak,prel,mgr);
	}
	void execute(Fd::PreProcessor::PreProcessrel& prel,SAMPLE_TYPE t) {
		Fd::bs X; for (uint32_t i = 0; i < c->attri_size_; ++i)X.set(i);
		Fd::bs Y; Y = X; 
				
		for (uint32_t i = 0; i < c->attri_size_ + 1; ++i)if (Y[i])toValidYind[0].push_back(i);

		double min_bound = c->err_bound_;
		auto be = std::chrono::high_resolution_clock::now();
		truly_sample_size = get_bitskvs(t, prel, sample_size_bound);
		auto en = std::chrono::high_resolution_clock::now();
		timecnter_[get_name() + "|" + "fas-sampler:"] = std::chrono::duration<double>(en - be).count();
		std::cout << "sample ok!\n";
		std::cout <<"agr size:" << bitskvs.size() << "tot sample size" << truly_sample_size << '\n';
		auto confi = CONF_PRE(FdCommon::InductorConfig::SIGNIFICANCE);//CONF_PRE::N5;
		sign_bound.get_bound(false) = over_Z(unknown_peak_bound(truly_sample_size, c->err_bound_, ubound), truly_sample_size, confi);
		sign_bound.get_bound(true) = over_Z(c->err_bound_, truly_sample_size, confi);
		be = std::chrono::high_resolution_clock::now();
#ifdef PARALLEL_SEARCHSPACE
		for (auto& bits : bitskvs) {
			ratio_bitskvs.push_back({ bits.first,(double)bits.second / truly_sample_size });
		}
		std::unordered_map<Fd::bs, TreeNode> to_check_map;
		std::vector<std::pair<uint32_t,std::future<std::vector<std::pair<Fd::bs,double>>>>> futures_with_id;
		for (auto& ind : toValidYind[0]) {
			futures_with_id.push_back({ind,std::async(std::launch::async, [this,&X,&ind]() {
				return search_task(X,ind);
			})});
		}
		for (auto& fut : futures_with_id) {
			auto rel = fut.second.get();
			for (auto& to_check_node : rel) {
				auto insert_rel = to_check_map.insert({ to_check_node.first,TreeNode() });
				insert_rel.first->second.lhs = to_check_node.first;
				insert_rel.first->second.rhs.set(fut.first);
				if (insert_rel.first->second.cnt_id.second == 0) {
					insert_rel.first->second.cnt_id = global_rel_vm.alloc(c->attri_size_ + 1);
				}
				global_rel_vm.ind_val(fut.first, insert_rel.first->second.cnt_id) = to_check_node.second;
			}
		}
		futures_with_id.clear();
		for (auto& node : to_check_map) {
			to_check_fds.push_back(node.second);
		}
#else
		for (auto& bits : bitskvs) {
			ratio_bitskvs.push_back({ bits.first,(double)bits.second / truly_sample_size });
			MultiCandidate::CandiUnit candi({ bits.first,tmp_vm.alloc(c->attri_size_ + 1) });
			for (uint32_t i = 0; i < c->attri_size_; ++i) { if (!bits.first[i])tmp_vm.ind_val(i, candi.cnt_id) = ratio_bitskvs.back().second; };
			tmp_vm.ind_val(c->attri_size_, candi.cnt_id) = ratio_bitskvs.back().second;
			candidates[0].candi.push_back(std::move(candi));
		}	
		exhaustive_search_auc_afd_inner(X, Y, 0, 0);
#endif

		en = std::chrono::high_resolution_clock::now();
		timecnter_[get_name() + "|" + "nonAFD-sampler:"] = std::chrono::duration<double>(en - be).count();
		if (t == RANDOM) {
			be = std::chrono::high_resolution_clock::now();
			for (uint32_t i = 0; i < c->attri_size_; ++i) {
				for (auto& bits : container) {
					if (bits.second[i]) {
						rel.maximal_afd_and_auc[i].candi.push_back(bits.first);
					}
				}
				if (rel.maximal_afd_and_auc[i].candi.empty()) {
					if ((1-(double)prel.plis[i].get_max_agr_size() / c->get_tot_agr_size()) >= c->err_bound_) {
						rel.maximal_afd_and_auc[i].candi.push_back(Fd::bs());
					}
				}
			}
			exact_caculate_(prel);
			en = std::chrono::high_resolution_clock::now();
			timecnter_[get_name() + "|" + "caculate_pli:"] = std::chrono::duration<double>(en - be).count();
		}
		else {

			for (uint32_t i = 0; i < c->attri_size_ + 1; ++i) {
				for (auto& bits : container) {
					if (bits.second[i]) {
						rel.maximal_afd_and_auc[i].candi.push_back(bits.first);
					}
					if (container.empty()) {
						rel.maximal_afd_and_auc[i].candi.push_back(Fd::bs());
					}
				}
				for (auto& bits : to_check_fds) {
					if (bits.rhs[i]) {
						if (i != c->attri_size_ && global_rel_vm.ind_val(i, bits.cnt_id) >= c->err_bound_) {
							rel.maximal_afd_and_auc[i].candi.push_back(bits.lhs);
						}
					}
				}
			}			
		}
		be = std::chrono::high_resolution_clock::now();
		SimpleHitFind finder; finder.init(c->attri_size_);
		for (uint32_t i = 0; i < c->attri_size_; ++i) {
			rel.maximal_afd_and_auc[i].shrink_bits_by_sup();
			auto peak = Fd::bs().set(); peak.reset(i);
			finder.find_cov(rel.maximal_afd_and_auc[i].candi, peak);
			rel.minimal_afd_and_auc[i].candi = std::move(finder.rel);
		}
		en = std::chrono::high_resolution_clock::now();
		timecnter_[get_name() + "|" + "hitting_sets:"] = std::chrono::duration<double>(en - be).count();
	}
};
void pyro_style_print(std::ofstream& ofs, Fd::bs bits, uint32_t attri_size) {
	ofs << "[";
	for (uint32_t i = 0; i < attri_size; ++i) {
		if (bits[i])ofs << i + 1 << ",";
	}
	ofs << "]";
}
void json_filter(
	std::string fileout,
	std::string another_json
) {
	std::ifstream ifs(another_json);
	std::ofstream ofs(fileout);
	nlohmann::json read_json;
	nlohmann::json out_json;
	ifs >> read_json;
	std::unordered_set<std::string> by_sup;
	
	uint32_t r_cnt = 0, s_cnt = 0, tot_cnt = 0, ori_cnt = 0;
	for (auto& arr : read_json) {
		ori_cnt += arr["rhs"].size();
		nlohmann::json obj;
		size_t si = arr["filter_by"].size();
		bool check = false;
		//ori_cnt += si;
		for (uint32_t i = 0; i < si; ++i) {
			std::string s = arr["filter_by"][i];
			//if(s=="_by_sup_func")by_sup.insert(arr["rhs"][i]);
			if (s.find("related") != std::string::npos) {
				r_cnt++;
			}
			else if (s.find("sup") != std::string::npos) {
				s_cnt++;
			}

			if (s.empty()) {
				tot_cnt++;
				double sup = arr["sup"];
				double err = arr["err"][i];
				if (err / sup > 0.1)continue;
				obj["rhs"].push_back(arr["rhs"][i]);
				obj["err"].push_back(arr["err"][i]);
				check = true;
			}
		}
		if (check) {
			//obj["filter_by"] = arr["filter_by"];
			obj["lhs"] = arr["lhs"];
			obj["sup"] = arr["sup"];
			out_json.push_back(obj);
		}
	}
	std::cout << ori_cnt<<',' << r_cnt <<',' << s_cnt <<',' << tot_cnt;
	ofs << out_json;
	//exit(0);
}

void json_filter1(
	std::string fileout,
	std::string another_json
) {
	std::ifstream ifs(another_json);
	std::ofstream ofs(fileout);
	nlohmann::json read_json;
	nlohmann::json out_json;
	ifs >> read_json;
	std::unordered_set<std::string> by_sup;
	uint32_t cnt = 0;
	std::vector<std::string> vec = { "ca_country", "d_holiday","d_following_holiday"};
	std::cout << read_json.size() << "\n";
	for (auto& arr : read_json) {
		nlohmann::json obj;
		size_t si = arr["filter_by"].size();
		bool check = false;
		/*if (arr["lhs"].size() == 1 && arr["lhs"][0] == "i_item_sk") {
			std::cout << 'c';
		}*/
			for (uint32_t i = 0; i < si; ++i) {
			std::string s = arr["filter_by"][i];
			//if(s=="_by_sup_func")by_sup.insert(arr["rhs"][i]);
			bool notfind = std::find_if(vec.begin(), vec.end(), [&arr, &i](const std::string& t) {
				std::string s = arr["rhs"][i];
				return s.find(t) != std::string::npos;
				}) == vec.end();

			if (notfind) {
				double sup = arr["sup"];
				double err = arr["err"][i];
				if (err / sup > 0.1)continue;
				obj["rhs"].push_back(arr["rhs"][i]);
				obj["err"].push_back(arr["err"][i]);
				check = true;
			}
			else if (s.empty()) {
				double sup = arr["sup"];
				double err = arr["err"][i];
				if (err / sup > 0.1)continue;
				obj["rhs"].push_back(arr["rhs"][i]);
				obj["err"].push_back(arr["err"][i]);
				check = true;
			}
		}
		if (check) {
			cnt++;
			//obj["filter_by"] = arr["filter_by"];
			obj["lhs"] = arr["lhs"];
			obj["sup"] = arr["sup"];
			out_json.push_back(obj);
		}
	}
	std::cout << cnt;
	for (auto& s : by_sup) { std::cout << s << '\n'; }
	ofs << out_json;
	//exit(0);
}
void json_filter2(
	std::string fileout,
	std::string another_json,
	std::string col_file,
	Fd::PreProcessor::PreProcessrel& prel,
	Fd::Context* c
) {
	PliManager mgr(c);
	mgr.init(prel);
	std::ifstream ifs(another_json);
	auto cols = Colreader(col_file);
	std::ofstream ofs(fileout);
	nlohmann::json read_json;
	nlohmann::json out_json;
	ifs >> read_json;
	auto find_ind = [&cols](const std::string& s) {
		uint32_t k = 0;
		for (; k < cols.size(); ++k) {
			if (s.find(cols[k]) != std::string::npos) {
				break;
			}
		}
		return k;
		};
	for (auto& arr : read_json) {
		nlohmann::json obj = arr;
		size_t lsi = arr["lhs"].size();
		Fd::bs lhs;
		for (uint32_t j = 0; j < lsi; ++j) {
			lhs.set(find_ind(arr["lhs"][j]));
		}
		double ltri = (double)mgr.get_or_create(lhs)->origin_vec_.size() / c->rec_size_;
		if (ltri >= 0.2) {
			obj["red"].push_back(ltri);
			out_json.push_back(obj);
		}
	}
	ofs << out_json;
}
void json_style_fileout(
	std::string fileout,
	Fd::PreProcessor::PreProcessrel& prel,
	Fd::Context* c,
	const std::unordered_map<Fd::bs, Fd::bs>& rel,
	std::vector<std::pair<Fd::bs, double>>& pbs,
	bool check_err,
	std::vector<std::string>& cols
) {
	PliManager mgr(c); mgr.init(prel);
	double tot_mean_cnt = 0;
	std::ofstream ofs(fileout, std::ios_base::app);
	std::vector<double> x;
	std::vector<uint32_t> rhss;
	std::vector<double>estimate_err_cnt(c->attri_size_);
	nlohmann::ordered_json arr = nlohmann::ordered_json::array();
	fdfilter fi(c);
	for (auto& fd : rel) {
		double estimate_sup_cnt = 0;
		rhss.clear();
		for (uint32_t i = 0; i < c->attri_size_; ++i) {
			if(fd.second[i])rhss.push_back(i);
			estimate_err_cnt[i] = 0;
		}
		if (check_err) {
			for (auto& bkv : pbs) {
				if ((bkv.first & fd.first) == fd.first) {
					estimate_sup_cnt += bkv.second;
					for (auto& rhs:rhss) {
						if (!bkv.first[rhs])
							estimate_err_cnt[rhs] += bkv.second;
					}
				}
			}
		}
		nlohmann::ordered_json obj; 
		obj["lhs"] = nlohmann::json::array();
		obj["rhs"] = nlohmann::json::array();
		if (!cols.empty()) {
			for (uint32_t i = 0; i < c->attri_size_; ++i) {
				if (fd.first[i])obj["lhs"].push_back(cols[i] + std::to_string(i));
			}
			for (uint32_t i = 0; i < c->attri_size_; ++i) {
				if (fd.second[i])obj["rhs"].push_back(cols[i] + std::to_string(i));
			}
		}
		else {
			for (uint32_t i = 0; i < c->attri_size_; ++i) {
				if (fd.first[i])obj["lhs"].push_back(i);
			}
			for (uint32_t i = 0; i < c->attri_size_; ++i) {
				if (fd.second[i])obj["rhs"].push_back(i);
			}
		}
		if (cols.empty()) {
			if (fd.second[c->attri_size_])obj["rhs"].push_back(c->attri_size_);
		}
		else {
			if (obj["rhs"].empty())continue;
		}
		obj["sup"] = estimate_sup_cnt;
		obj["err"] = nlohmann::json::array();
		////obj["red"] = ((double)mgr.get_or_create(fd.first)->reapeated_cnt()/ c->rec_size_);
		for (auto& rhs:rhss) {
			obj["err"].push_back(estimate_err_cnt[rhs]);
		}

		if (!cols.empty()) {
			for (auto& rhs : rhss) {
				auto reason = fi.filter(estimate_sup_cnt, estimate_err_cnt[rhs], prel, rhs);
				obj["filter_by"].push_back(reason);
			}
		}
		arr.push_back(obj);
	}
	std::sort(arr.begin(), arr.end(),
		[](const nlohmann::json& a, const nlohmann::json& b) {
			return a["sup"].get<double>() > b["sup"].get<double>();
		});
	ofs << arr.dump();
}
struct pyro_style_t {
	Fd::bs lhs;
	double err;
};
std::vector<std::vector<pyro_style_t>> read_from_json(std::string file, uint32_t attri_size,bool is_str = false) {
	std::vector<std::vector<pyro_style_t>> afd(attri_size + 1);
	std::ifstream ifs(file);
	nlohmann::json js;
	ifs >> js;
	ifs.close();
	if(is_str){
		for (auto& fd : js) {
			std::vector<std::string> lhss = fd["lhs"];
			std::vector<std::string> rhss = fd["rhs"];
			Fd::bs lhs_bits;
			for (auto& lhs : lhss) {
				std::string lhs_ = lhs;
				size_t pos = lhs_.size();
				while (pos > 0 && std::isdigit(static_cast<unsigned char>(lhs_[pos - 1]))) {
					--pos;
				}

				if (pos < lhs_.size()) {
					auto lhs_ind = std::stoi(lhs_.substr(pos));
					lhs_bits.set(lhs_ind);
				}
				/*
				auto pos = lhs_.find(',');
				auto lhs_ind = std::stoi(lhs_.substr(pos + 1));
				lhs_bits.set(lhs_ind);*/
			}
			for (auto& rhs : rhss) {
				std::string rhs_ = rhs;
				size_t pos = rhs_.size();
				while (pos > 0 && std::isdigit(static_cast<unsigned char>(rhs_[pos - 1]))) {
					--pos;
				}

				//if (pos < rhs_.size()) {
				auto rhs_ind = std::stoi(rhs_.substr(pos));
				afd[rhs_ind].push_back({ lhs_bits });
				//}
				/*auto pos = rhs_.find(',');
				auto rhs_ind = std::stoi(rhs_.substr(pos + 1));
				afd[rhs_ind].push_back({ lhs_bits };*/
			}
			if (rhss.empty()) {
				afd[attri_size].push_back({ lhs_bits });
			}
		}
	}
	else {
		for (auto& fd : js) {
			std::vector<uint32_t> lhss = fd["lhs"];
			std::vector<uint32_t> rhss = fd["rhs"];
			Fd::bs lhs_bits;
			for (auto& lhs : lhss) {
				lhs_bits.set(lhs);
			}
			for (auto& rhs : rhss) {
				afd[rhs].push_back({ lhs_bits });
			}
			if (rhss.empty()) {
				afd[attri_size].push_back({ lhs_bits });
			}
		}
	}
	return afd;
}
std::vector<std::vector<pyro_style_t>> read_from_pyro(std::string file, uint32_t attri_size) {
	std::ifstream ifs(file);
	std::string line;
	std::vector<std::vector<pyro_style_t>> afd(attri_size+1);
	double err,sup;
	while (std::getline(ifs, line)) {
		if (line[0] == '=')break;
		bool lhs_or_rhs = false;
		Fd::bs lhs; uint32_t rhs = Fd::EMPTY_MARK;
		bool has = false;
		for (uint32_t i = 0; i < line.size(); ++i) {
			if (line[i] == '[') {
				has = true;
				i++;
				while (1) {
					if (line[i] == ',') { i++; continue; }
					else if (!isdigit(line[i])) break;
					uint32_t num = 0;
					while (isdigit(line[i])) {
						num = line[i] - '0' + num * 10;
						i++;
					}
					if (!lhs_or_rhs)lhs.set(num - 1);
					else rhs = num - 1;
				}
				lhs_or_rhs = true;
			}
			if (line[i] == 'e' && line[i + 1] == 'r' && line[i + 2] == 'r') {
				i += 4;
				char* end = nullptr;
				err = std::strtod(&line[i], &end);
				i = end - line.data();
			}
		}
		if (has) {
			if (rhs==Fd::EMPTY_MARK) {
				afd.back().push_back({ lhs,err});
			}
			else {
				afd[rhs].push_back({ lhs,err});
			}
		}
	}
	return afd;
}
void meaninful_reader(
	std::string before_json,
	std::string meaning_json,
	uint32_t attri_size,
	bool is_read_from_pyro = false
) {

	uint32_t before_tot_union_cnter = 0;
	uint32_t before_tot_cnter = 0;
	uint32_t before_meaningful_union_cnter = 0;
	uint32_t before_meaningful_cnter = 0;
	std::ifstream ifs1(before_json);
	nlohmann::json meaning_fds;
	std::vector<std::vector<pyro_style_t>> before_fds;
	if (is_read_from_pyro) {
		before_fds = read_from_pyro(before_json, attri_size);
	}
	else {
		before_fds = read_from_json(before_json, attri_size,true);
	}
	std::unordered_set<Fd::bs>tot_lhss;
	{
		for (auto& fds : before_fds) {
			for (auto& lhs : fds) {
				before_tot_cnter++;
				tot_lhss.insert(lhs.lhs);
			}
		}
		before_tot_union_cnter = tot_lhss.size();
		tot_lhss.clear();
	}
	auto meaningful_fds = read_from_json(meaning_json, attri_size,true);
	for (uint32_t i = 0; i < attri_size; ++i) {
		std::unordered_set<Fd::bs> lhss;
		for (auto& lhs : meaningful_fds[i]) {
			lhss.insert(lhs.lhs);
		}
		for (auto& lhs : before_fds[i]) {
			if (lhss.find(lhs.lhs) != lhss.end()) {
				before_meaningful_cnter++;
				tot_lhss.insert(lhs.lhs);
			}
		}
	}
	before_meaningful_union_cnter = tot_lhss.size();
	std::cout << "tot:" << before_tot_cnter << "/" << before_meaningful_cnter << ",union:" << before_tot_union_cnter << '/' << before_meaningful_union_cnter << '\n';
}
void cmp_with_golden(
	std::string mega,
	std::string statistics,
	std::string golden,
	Fd::Context* c
) {
	auto golden_ = read_from_json(golden, c->attri_size_);
	auto mega_ = read_from_json(mega, c->attri_size_);
	std::ofstream ofs(statistics, std::ios::app);
	
	std::vector<Fd::bs> s1(mega_.back().size()), s2(golden_.back().size());
	std::transform(mega_.back().begin(), mega_.back().end(), s1.begin(), [](auto& pbs) {
		return pbs.lhs;
		});
	std::transform(golden_.back().begin(), golden_.back().end(), s2.begin(), [](auto& pbs) {
		return pbs.lhs;
		});
	ofs << "fd:\n";
	uint64_t fd_g = 0;
	auto jac_dis = caculate_dif{ 0,0,0,0,0 };
	for (uint32_t i = 0; i < c->attri_size_; ++i) {
		ofs << "rhs:" << i+1 << "\n";
		s1.resize(mega_[i].size());
		s2.resize(golden_[i].size());
		std::transform(mega_[i].begin(), mega_[i].end(), s1.begin(), [](auto& pbs) {
			return pbs.lhs;
			});
		std::transform(golden_[i].begin(), golden_[i].end(), s2.begin(), [](auto& pbs) {
			return pbs.lhs;
			});
		fd_g += golden_[i].size();
		auto dd = jaccard_dis(s1, s2, c->err_bound_);
		if (!s2.empty()) {
			uint32_t ii = 0;
			for (auto& fds: s2) {
				pyro_style_print(ofs, fds, c->attri_size_); ofs << '\n';
				ii++;
				if (ii == 10)break;
			}
		}
		if (!dd.diff.empty()) {
			ofs << "this rel has, but golden not has: \n";
			uint32_t ii = 0;
			for (auto& diff : dd.diff) {
				pyro_style_print(ofs, diff.first, c->attri_size_);
				ofs << ", truly maybe: ";
				pyro_style_print(ofs, diff.second, c->attri_size_);
				ofs << "\n";
				ii++;
				if (ii == 10) { ofs << "top10 limit\n"; break; }
			}
		}
		jac_dis.notfit_higher += dd.notfit_higher;
		jac_dis.overfit += dd.overfit;
		jac_dis.unfit += dd.unfit;
		jac_dis.wholefit += dd.wholefit;
	}
	ofs << "golden:" << fd_g << "\n";
	ofs << "notfit:" << jac_dis.notfit_higher << " whole:" << jac_dis.wholefit << " overfit:" << jac_dis.overfit << " unfit:" << jac_dis.unfit << "\n";
}
void cmp_with_pyro(
	std::string p,
	std::string p_json,
	std::string golden,
	std::string outfile,
	Fd::Context* c) {
	auto p_ = read_from_pyro(p, c->attri_size_);
	auto golden_ = read_from_json(golden, c->attri_size_);
	std::ofstream json_ofs(p_json);
	nlohmann::ordered_json allfds;
	for (uint32_t attri = 0; attri < c->attri_size_ + 1; ++attri) {
		auto& p = p_[attri];
		std::sort(p.begin(), p.end(), [](auto& b1, auto& b2) {
			if (b1.lhs.count() == b2.lhs.count()) {
				return Fd::bscomp()(b1.lhs, b2.lhs);
			}
			return b1.lhs.count() > b2.lhs.count();
			});
		uint32_t k = 0;
		for (uint32_t i = 0; i < p.size(); ++i) {
			auto& X = p[i].lhs;
			bool flag = true;
			for (uint32_t j = 0; j < i; ++j) {
				auto& Y = p[j].lhs;
				if ((X & Y) == X) {
					flag = false;
					break;
				}
			}
			if (flag) {
				p[k] = p[i];
				k++;
			}
		}
		p.resize(k);
		nlohmann::ordered_json arr = nlohmann::json::array();
		for (auto& fd : p) {
			nlohmann::ordered_json obj;
			obj["lhs"] = nlohmann::json::array();
			obj["rhs"] = nlohmann::json::array();
			obj["err"] = fd.err;
			for (uint32_t i = 0; i < c->attri_size_; ++i) {
				if (fd.lhs[i])obj["lhs"].push_back(i + 1);
			}
			obj["rhs"].push_back(attri);
			arr.push_back(obj);
		}
		allfds.push_back(arr);
	}
	json_ofs << allfds.dump();
	std::ofstream ofs(outfile);
	std::vector<Fd::bs> s1(p_.back().size()), s2(golden_.back().size());
	std::transform(p_.back().begin(), p_.back().end(), s1.begin(), [](auto& pbs) {
		return pbs.lhs;
		});
	std::transform(golden_.back().begin(), golden_.back().end(), s2.begin(), [](auto& pbs) {
		return pbs.lhs;
		});
	ofs << "fd:\n";
	auto jac_dis = caculate_dif{ 0,0,0,0,0 };
	uint64_t fd_g = 0;
	for (uint32_t i = 0; i < c->attri_size_; ++i) {
		ofs << "rhs:" << i + 1 << "\n";
		s1.resize(p_[i].size());
		s2.resize(golden_[i].size());
		std::transform(p_[i].begin(), p_[i].end(), s1.begin(), [](auto& pbs) {
			return pbs.lhs;
			});
		std::transform(golden_[i].begin(), golden_[i].end(), s2.begin(), [](auto& pbs) {
			return pbs.lhs;
			});
		fd_g += golden_[i].size();
		auto dd = jaccard_dis(s1, s2, c->err_bound_);
		if (!dd.diff.empty()) {
			ofs << "this rel has, but golden not has: \n";
			uint32_t ii = 0;
			for (auto& diff : dd.diff) {
				pyro_style_print(ofs, diff.first, c->attri_size_);
				ofs << ", truly maybe: ";
				pyro_style_print(ofs, diff.second, c->attri_size_);
				ofs << "\n";
				ii++;
				if (ii == 10) { ofs << "top10 limit\n"; break; }
			}
		}
		jac_dis.notfit_higher += dd.notfit_higher;
		jac_dis.overfit += dd.overfit;
		jac_dis.unfit += dd.unfit;
		jac_dis.wholefit += dd.wholefit;
	}
	ofs << "golden:" << fd_g << "\n";
	ofs << "notfit:" << jac_dis.notfit_higher << " whole:" << jac_dis.wholefit << " overfit:" << jac_dis.overfit << " unfit:" << jac_dis.unfit << "\n";
}
void bruce_force_vali(
	Fd::PreProcessor::PreProcessrel& prel,
	PliManager& mgr,
	Fd::bs s,
	uint32_t attri,
	caculate_dif& jac_dis,
	Fd::Context* c) {
	Fd::PliClass* pp, * rpp;
	bool has_check = false;

	for (uint32_t i = 0; i < c->attri_size_; ++i) {
		if (s[i]) {
			s.reset(i);
			pp = mgr.get_or_create(s);
			double d1 = (double)pp->get_max_agr_size() /
				c->get_tot_agr_size();

			if (attri != c->attri_size_) {
				rpp = Fd::PointMulti()(pp, attri, prel);
				double d2 = (double)rpp->get_max_agr_size() /
					c->get_tot_agr_size();
				delete rpp;
				if (d1 - d2 <= c->err_bound_) {
					jac_dis.overfit++;
					has_check = true;
					break;
				}
			}
			s.set(i);
		}
	}
	if (!has_check) {
		auto pp = mgr.get_or_create(s);
		double d1 = (double)pp->get_max_agr_size() / c->get_tot_agr_size();
		if (attri != c->attri_size_) {
			rpp = Fd::PointMulti()(pp, attri, prel);
			double d2 = (double)rpp->get_max_agr_size() /
				c->get_tot_agr_size();
			delete rpp;
			if (d1 - d2 >= c->err_bound_) {
				jac_dis.unfit++;
				has_check = true;
			}
		}
	}
	if (!has_check)jac_dis.wholefit++;
}
void cmp_with_pyro_not_really(
	Fd::PreProcessor::PreProcessrel& prel,
	std::string p,
	std::string ours_json,
	std::string outfile,
	Fd::Context* c
) {
	std::ofstream ofs(outfile,std::ios::app);
	auto o_ = read_from_json(ours_json, c->attri_size_);
	auto p_ = read_from_pyro(p, c->attri_size_);
	for (uint32_t attri = 0; attri < c->attri_size_ + 1; ++attri) {
		auto& p = p_[attri];
		std::sort(p.begin(), p.end(), [](auto& b1, auto& b2) {
			if (b1.lhs.count() == b2.lhs.count()) {
				return Fd::bscomp()(b1.lhs, b2.lhs);
			}
			return b1.lhs.count() < b2.lhs.count();
			});
		uint32_t k = 0;
		for (uint32_t i = 0; i < p.size(); ++i) {
			auto& X = p[i].lhs;
			bool flag = true;
			for (uint32_t j = 0; j < i; ++j) {
				auto& Y = p[j].lhs;
				if ((X & Y) == Y) {
					flag = false;
					break;
				}
			}
			if (flag) {
				p[k] = p[i];
				k++;
			}
		}
		p.resize(k);
	}

	PliManager mgr(c); mgr.init(prel);
	std::vector<Fd::bs> s1;
	std::vector<Fd::bs> s2;
	auto jac_dis_o = caculate_dif{ 0,0,0,0,0};
	auto jac_dis_p = caculate_dif{ 0,0,0,0,0};
	for (uint32_t attri = 0; attri < c->attri_size_; ++attri) {
		s2.resize(o_[attri].size());
		std::transform(o_[attri].begin(), o_[attri].end(), s2.begin(), [](auto& pbs) {
			return pbs.lhs;
			});
		s1.resize(p_[attri].size());
		std::transform(p_[attri].begin(), p_[attri].end(), s1.begin(), [](auto& pbs) {
			return pbs.lhs;
			});

		{
			uint32_t kk = 0;
			std::vector<Fd::bs> dst_vec;
			std::unordered_set<Fd::bs> ss;
			for (auto& s : s1)ss.insert(s);
			for (auto& d : s2) {
				auto itr = ss.find(d);
				if (itr == ss.end()) {
					dst_vec.push_back(d);
				}
				else {
					ss.erase(itr);
					kk++;
				}
			}
			jac_dis_o.wholefit += kk;
			jac_dis_p.wholefit += kk;
			s2 = std::move(dst_vec);
			s1 = std::vector<Fd::bs>(ss.begin(), ss.end());
		}
		std::cout << "cur validate:" << attri << "\n";
		std::cout << s2.size() << " " << s1.size() << "\n";
		for (auto& s : s2) {
			bruce_force_vali(prel, mgr, s, attri, jac_dis_o, c);
		}
		for (auto& s : s1) {
			bruce_force_vali(prel, mgr, s, attri, jac_dis_p, c);
		}
		//std::cout << "ours: " << "whole : " << jac_dis_o.wholefit << "unfit: " << jac_dis_o.unfit << "overfit: " << jac_dis_o.overfit << '\n';
		//std::cout << "pyros: " << "whole : " << jac_dis_p.wholefit << "unfit: " << jac_dis_p.unfit << "overfit: " << jac_dis_p.overfit << '\n';
		std::cout << "ours: " << "non-overfit : " << jac_dis_o.wholefit + jac_dis_o.unfit << "overfit: " << jac_dis_o.overfit << '\n';
		std::cout << "pyros: " << "non-overfit : " << jac_dis_p.wholefit + jac_dis_p.unfit << "overfit: " << jac_dis_p.overfit << '\n';
	}
	ofs <<"ours: " << "non-overfit : " << jac_dis_o.wholefit + jac_dis_o.unfit << "overfit: " << jac_dis_o.overfit << '\n';
	ofs <<"pyros: " << "non-overfit : " << jac_dis_p.wholefit + jac_dis_p.unfit << "overfit: " << jac_dis_p.overfit << '\n';
}