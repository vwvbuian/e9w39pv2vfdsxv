#pragma once
#include <bitset>
#include <vector>
#include <map>
#include <unordered_set>
#include "config.h"
#include "immintrin.h"
#include <cstring>
//#define PARALLEL_VALIDATION
//#define PARALLEL_SORT
#define SOLVE_UNKNOWN
//#define PARALLEL_SEARCHSPACE //

namespace FdCommon {
	using ull = unsigned long long;
	const uint32_t bssize = 128;
	using bs = std::bitset<bssize>;
	const uint32_t ullbitsize = sizeof(ull) * 8;
	const uint32_t EMPTY_MARK = 0x7fffffff;
	class Plugin;
	class OneHotBsSet {
		std::vector<uint32_t> origin_vec;//根据origin_vec的位置得到其在view中的位置
	public:
		std::vector<uint32_t> view_vec;
	public:
		OneHotBsSet() {}
		OneHotBsSet(uint32_t attri_size) {
			reserve(attri_size);
		}
		//返回view_vec中值为val的下一个更大的值的位置
		uint32_t find_next(uint32_t val) {
			return origin_vec[val];
		}
		bs to_bs() {
			bs lhs_;
			for (auto& attri_i : view_vec) {
				lhs_.set(attri_i);
			}
			return lhs_;
		}
		void set_view(const bs& bs_) {
			view_vec.clear();
			for (uint32_t i = 0; i < origin_vec.size(); ++i) {
				if (bs_[i]) {
					view_vec.push_back(i);
				}
			}
		}
		void set(const bs& bs_) {
			view_vec.clear();
			for (uint32_t i = 0; i < origin_vec.size(); ++i) {
				if (bs_[i]) {
					view_vec.push_back(i);
				}
				origin_vec[i] = view_vec.size();
			}
		}
		void reserve(uint32_t attri_size) {
			origin_vec.resize(attri_size);
			view_vec.reserve(attri_size);
		}
	};
	class ConstSet {
		std::vector<bool>has;
	public:
		std::vector<uint32_t>which;
		void reset() {
			std::fill(has.begin(), has.end(), false);
			which.clear();
		}
		void resize(uint32_t k) {
			has.resize(k, false);
		}
		void insert(uint32_t i) {
			if (!has[i]) {
				which.push_back(i);
				has[i] = true;
			}
		}
	};
	class ConstMap {
		std::vector<bool>has;
		std::vector<uint32_t>val;
	public:
		std::vector<uint32_t>which;
		void reset() {
			std::fill(has.begin(), has.end(), false);
			which.clear();
		}
		void resize(uint32_t k) {
			has.resize(k, false);
			val.resize(k, 0);
		}
		void insert(uint32_t i, uint32_t v) {
			if (!has[i]) {
				which.push_back(i);
				has[i] = true;
				val[i] = v;
			}
		}
		bool find(uint32_t i) {
			return has[i];
		}
		uint32_t& getV(uint32_t i) {
			has[i] = true;
			return val[i];
		}
	};
	struct bscomp {
		bool operator()(const bs& b1, const bs& b2) const {
	#ifdef _MSC_VER
			unsigned long long bs_batch_size = (b1.size() + 63) / 64;;
			while (bs_batch_size--) {
				if (b1._Getword(bs_batch_size) != b2._Getword(bs_batch_size))
					return b1._Getword(bs_batch_size) < b2._Getword(bs_batch_size);
			}
	#else
		//ub, but it may be works
			return std::memcmp(&b1, &b2, sizeof(b1)) < 0;
	#endif
			return false;//没比出结果，全等，false
		}
	};
	struct bstoString {
		std::string operator()(const bs& b1) const {
			/*unsigned long long bs_batch_size = (b1.size() + 63) / 64;
			std::string s;
			while (bs_batch_size--) {
				s = s + std::to_string(b1._Getword(bs_batch_size));
			}*/
			return  b1.to_string();
		}
	};
	struct PliClass {
		//std::vector<std::vector<uint32_t>>inner_;
		std::vector<uint32_t> origin_vec_;
		std::vector<std::pair<uint32_t, uint32_t>> scopes_;
		uint32_t max_cnt_ = 0;
		uint32_t reapeated_cnt() {
			uint32_t rel = 0;
			for (auto& s : scopes_)rel += s.second - s.first;
			return rel;
		}
		uint64_t cluster_size(uint32_t sid) { return scopes_[sid].second - scopes_[sid].first; };
		uint32_t cluster_num() { return scopes_.size(); }
		uint64_t get_max_agr_size() {
			uint64_t rel = 0;
			for (uint32_t i = 0; i < cluster_num(); ++i) {
				rel += (cluster_size(i) * cluster_size(i) - cluster_size(i))/2;
			}
			return rel;
		}
		void pad_to_multi(uint32_t multi) { origin_vec_.resize(((origin_vec_.size() + multi - 1) / multi) * multi); };
	};
	class Context {
	public:
		Context(Plugin* plugin, uint32_t attri_size, uint32_t rec_size, bool issuperGraph,double err_bound) :
			plugin_(plugin), attri_size_(attri_size), rec_size_(rec_size), issuperGraph_(issuperGraph), err_bound_(err_bound) {
		}
		uint64_t get_tot_agr_size() {
			return ((uint64_t)rec_size_ * rec_size_ - rec_size_) / 2;
		}
		double err_bound_;
		Plugin* plugin_;
		uint32_t attri_size_;
		uint32_t rec_size_;
		bool issuperGraph_;
		std::vector<std::string> attris_;
	};
	class ProcessorAbstract {
	protected:
		const std::string name_;
		Context* context_;
		std::unordered_map<std::string, double> timecnter_;
		ProcessorAbstract(std::string name, Context* context) :name_(name), context_(context) {};
	public:
		friend ProcessorAbstract operator+(const ProcessorAbstract& p1, const ProcessorAbstract& p2) {
			ProcessorAbstract p("tmp", nullptr);
			double rel = 0;
			for (auto& ele : p1.timecnter_) {
				rel += ele.second;
			}
			for (auto& ele : p2.timecnter_) {
				rel += ele.second;
			}
			p.timecnter_["total_time"] = rel;
			return p;
		}
		friend std::ostream& operator<<(std::ostream& os, const ProcessorAbstract& p) {
			for (auto& ele : p.timecnter_) {
				os << ',' << ele.first << ":" << ele.second << 's';
			}
			return os;
		}
		friend std::ofstream& operator<<(std::ofstream& os, const ProcessorAbstract& p) {
			double tot = 0;
			//for (auto& ele : p.timecnter_) {
			//	tot += ele.second;
			//}
			//os << "total_time:" << tot;
			for (auto& ele : p.timecnter_) {

				os << ',' << ele.first << ":" << ele.second << 's';
			}
			return os;
		}
		const std::string& get_name() {
			return name_;
		}
	};
	template <class T>
	class DictTreeNode_p {
	public:
		uint32_t lhs_node;
		std::vector<T>children;//如果是uint32_t,就用node_storage,否则直接访问
		DictTreeNode_p(uint32_t lhs_node_) :lhs_node(lhs_node_) {
		}
		uint32_t offset_idx(uint32_t attri_idx) const{
			if (lhs_node == EMPTY_MARK)return attri_idx;
			return attri_idx - lhs_node - 1;
		}
		//假设attri_size = 3,lhs_node = 2,那么为3-2-1=0
		uint32_t get_size(uint32_t attri_size) const{
			if (lhs_node == EMPTY_MARK)return attri_size;
			return attri_size - lhs_node - 1;
		}
	};
	//如果将children结构改成vec+list就能做到有序的存在存储，但是算了，感觉list扩展开销更大
	class DictTree {
	private:
		class DictTreeNode_c : public DictTreeNode_p<DictTreeNode_c*> {
		public:
			bool is_leaf_node = false;
		public:
			bool find_super_inner(OneHotBsSet& bsset, uint32_t view_i) {
				if (view_i == bsset.view_vec.size()) {
					return true;
				}
				auto& child = children.at(offset_idx(bsset.view_vec[view_i]));
				if (child) {
					return child->find_super_inner(bsset, view_i + 1);
				}
				return false;
			}
			void add_inner(OneHotBsSet& bsset, uint32_t view_i, uint32_t attri_size) {
				if (view_i == bsset.view_vec.size()) {
					is_leaf_node = true;
					return;
				}
				uint32_t attri_ = bsset.view_vec[view_i];
				uint32_t real_idx = offset_idx(attri_);
				auto& child = children.at(real_idx);
				if (child) {
					child->add_inner(bsset, view_i + 1, attri_size); return;
				}
				child = new DictTreeNode_c(attri_);
				child->children.resize(child->get_size(attri_size), 0);
				child->add_inner(bsset, view_i + 1, attri_size); return;
			}
			void erase_inner(OneHotBsSet& bsset, uint32_t view_i, uint32_t attri_size) {
				if (view_i == bsset.view_vec.size()) {
					is_leaf_node = false;
					return;
				}
				uint32_t real_idx = offset_idx(bsset.view_vec[view_i]);
				auto& child = children.at(real_idx);
				if (child) {
					child->erase_inner(bsset, view_i + 1, attri_size);
				}
			}
			DictTreeNode_c(uint32_t attri_) :DictTreeNode_p (attri_) {}
		};
	private:
		OneHotBsSet bsset_;
		std::vector<std::pair<DictTreeNode_c*, bs>> general_stack_;
		DictTreeNode_c root_;
		uint32_t attri_size_;
	public:
		DictTree(uint32_t attri_size):root_(EMPTY_MARK) {
			bsset_.reserve(attri_size);
			general_stack_.reserve(1024);
			root_.children.resize(root_.get_size(attri_size));
			attri_size_ = attri_size;
		}
		const OneHotBsSet& easyget() const {
			return bsset_;
		}
		void add(bs lhs) {
			if (lhs.none()) { root_.is_leaf_node = true; return; }
			bsset_.set_view(lhs);
			root_.add_inner(bsset_, 0, attri_size_);
		}
		bool find_super(bs lhs) {
			return root_.find_super_inner(bsset_, 0);
		}
		void erase(bs lhs) {
			if (lhs.none()) { root_.is_leaf_node = false; return; }
			bsset_.set_view(lhs);
			root_.erase_inner(bsset_, 0, attri_size_);
		}
		bs findNearest(bs lhs) const{
			std::vector <std::pair<const DictTreeNode_c*, bs>> stack; stack.push_back({ &root_,0 });
			OneHotBsSet bsset; bsset.reserve(attri_size_); bsset.set(lhs);
			bs most_nearest = 0;
			while (!stack.empty()) {
				auto top = stack.back();
				stack.pop_back();
				if (top.first->is_leaf_node) {
					if (top.second.count() > most_nearest.count())most_nearest = top.second;
				}
				for (uint32_t i = top.first->lhs_node == EMPTY_MARK ? 0 : bsset.find_next(top.first->lhs_node); i < bsset.view_vec.size(); ++i) {
					auto real_idx = top.first->offset_idx(bsset.view_vec[i]);
					auto child = top.first->children.at(real_idx);
					if (child) {
						stack.emplace_back(child, top.second);
						stack.back().second.set(child->lhs_node);
					}
				}
			}
			return most_nearest;
		}
		void getGeneralandRemove(bs lhs, std::vector<bs>* container, bool need_reserve = false) {
			general_stack_.clear();
			general_stack_.emplace_back(&root_, 0);
			bsset_.set(lhs);
			while (!general_stack_.empty()) {
				auto top = general_stack_.back();
				general_stack_.pop_back();
				if (top.first->is_leaf_node) {
					top.first->is_leaf_node = need_reserve;
					if (container)container->push_back(top.second);
				}
				for (uint32_t i = top.first->lhs_node == EMPTY_MARK ? 0 : bsset_.find_next(top.first->lhs_node); i < bsset_.view_vec.size(); ++i) {
					auto real_idx = top.first->offset_idx(bsset_.view_vec[i]);
					auto child = top.first->children.at(real_idx);
					if (child) {
						general_stack_.emplace_back(child, top.second);
						general_stack_.back().second.set(child->lhs_node);
					}
				}
			}
		}
		bool findGeneral_special(bs lhs, uint32_t special = EMPTY_MARK) {
			general_stack_.clear();
			general_stack_.emplace_back(&root_, 0);
			bsset_.set(lhs);
			while (!general_stack_.empty()) {
				auto top = general_stack_.back();
				general_stack_.pop_back();
				for (uint32_t i = top.first == 0 ? 0 : bsset_.find_next(top.first->lhs_node); i < bsset_.view_vec.size(); ++i) {
					auto real_idx = top.first->offset_idx(bsset_.view_vec[i]);
					auto child = top.first->children.at(real_idx);
					if (child->is_leaf_node) {
						return true;
					}
					if (child) {
						general_stack_.emplace_back(child, top.second);
						general_stack_.back().second.set(child->lhs_node);
						if (special != EMPTY_MARK &&
							child->lhs_node > special && !top.second[special]
							) {//既不存在于孩子中，也不存在于之前的节点中
							general_stack_.pop_back();
							break;//剪枝
						}
					}
				}
			}
			return false;
		}
	};
}