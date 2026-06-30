#include "PreProcessor.h"
#include "FdCommon.h"
#include "FuncOnPreProcessor.h"
#include <execution>
#include <shared_mutex>
enum class CONF_PRE {
	SE0,SE5,
	E0,E5,
	N0,N1,N2,N3,N4,N5,N6,N7,N8,N9,N99,N999,NB
};
static constexpr double one_sided_Z(CONF_PRE c) {
	double z = 0;
	switch (c) {
	case CONF_PRE::SE0:
		z = 0.53; break;
	case CONF_PRE::SE5:
		z = 0.68; break;
	case CONF_PRE::E0:
		z = 0.92; break;
	case CONF_PRE::E5:
		z = 1.04; break;
	case CONF_PRE::N0:
		z = 1.28; break;
	case CONF_PRE::N1:
		z = 1.34; break;
	case CONF_PRE::N2:
		z = 1.41; break;
	case CONF_PRE::N3:
		z = 1.48; break;
	case CONF_PRE::N4:
		z = 1.56; break;
	case CONF_PRE::N5:
		z = 1.64; break;
	case CONF_PRE::N6:
		z = 1.75; break;
	case CONF_PRE::N7:
		z = 1.88; break;
	case CONF_PRE::N8:
		z = 2.06; break;
	case CONF_PRE::N9:
		z = 2.34; break;
	case CONF_PRE::N99:
		z = 3.09; break;
	case CONF_PRE::N999:
		z = 3.719; break;
	case CONF_PRE::NB:
		z = 4; break;
	}
	return z;
}
static constexpr double one_sided_alpha_of_Z(CONF_PRE c) {
	double z = 0;
	switch (c) {
	case CONF_PRE::SE0:
		z = 0.3; break;
	case CONF_PRE::SE5:
		z = 0.25; break;
	case CONF_PRE::E0:
		z = 0.2; break;
	case CONF_PRE::E5:
		z = 0.15; break;
	case CONF_PRE::N0:
		z = 0.1; break;
	case CONF_PRE::N1:
		z = 0.09; break;
	case CONF_PRE::N2:
		z = 0.08; break;
	case CONF_PRE::N3:
		z = 0.07; break;
	case CONF_PRE::N4:
		z = 0.06; break;
	case CONF_PRE::N5:
		z = 0.05; break;
	case CONF_PRE::N6:
		z = 0.04; break;
	case CONF_PRE::N7:
		z = 0.03; break;
	case CONF_PRE::N8:
		z = 0.02; break;
	case CONF_PRE::N9:
		z = 0.01; break;
	case CONF_PRE::N99:
		z = 0.001; break;
	case CONF_PRE::N999:
		z = 0.0001; break;
	case CONF_PRE::NB:
		z = 0.0000000000000001; break;
	}
	return z;
}
static constexpr bool is_huge_combination(uint32_t Rsize,uint32_t Xsize) {
	if (Xsize > Rsize - Xsize)Xsize = Rsize - Xsize;
	//if (Xsize != 3)return true; //Xsize != 3 will get best rel.
	return true;
	return false;
}
class fdfilter {
	Fd::Context* c_;
public:
	fdfilter(Fd::Context* c):c_(c) {
	}
	bool filter1(double lhs_sup , double err){
		return err / lhs_sup > 0.1;
	}
	//根据rhs非null部分的sup求一个大于等于sup的函数表达需要多少1-err才能确信是一个afd
	//如果只用纯err，大部分会过小，实际上还是需要用related_err来做这件事
	bool filter3(
		double lhs_sup,
		double err,
		Fd::PreProcessor::PreProcessrel& prel, uint32_t attri) {

		double not_null_max_agr = 1;
		double rhs_agr_max_agr =
			(double)prel.plis[attri].get_max_agr_size() /
			c_->get_tot_agr_size();//实际的tuple对
		double scaling_sup = rhs_agr_max_agr / not_null_max_agr;//div 0？
		//得到如果null不存在，那么rhs应当占据多少tuple对
		double boundary = std::min(std::pow(scaling_sup, 0.4), 1.);//参数越小限制越紧
		//pow计算得到在无null情况下的boundary，乘not_null放缩因子，得到在not_null中能够支持这条fd成立的证据占据多少
		//double cur_sup = not_null_max_agr - err;
		double cur_sup = 1 - err / lhs_sup;
		//由于是采样算法，总会有误差的，不可能百分百准确，因此
		
		//std::cout <<boundary<< "\n";
		double boundary_err = 1.f / c_->rec_size_;
		//0.98699 -> 
		//std::cout << not_null_max_agr << '\n' << boundary - boundary_err << '\n';
		return cur_sup <= boundary - boundary_err;
	}
	//这个如果根据err来，就只会在极端情况发挥作用，是否应当改成相对err
	//任意一个随着参数增大而增大的函数，介于0~1
	std::string filter(
		double lhs_sup,
		double err,Fd::PreProcessor::PreProcessrel& prel,uint32_t attri) {
		//if (filter2(err, prel, attri))return "by_sup_func";
		std::string s = "";
		if (filter3(lhs_sup, err, prel, attri))s += "_by_sup_func";
		if (filter1(lhs_sup, err))s += "_by_related_err";
		return s;
	}
};
uint64_t sign_sample_size(double p0,double cc,CONF_PRE c) {
	double z = one_sided_Z(c);
	constexpr double UINT64_MAX_D = UINT64_MAX;
	double rel = (p0 * (1 - p0) * z * z) / (cc * cc);
	if (rel > UINT64_MAX_D)return UINT64_MAX;
	return rel;
}
//Y识别率
double unknown_peak_bound(uint64_t sample_size, double bound, CONF_PRE c) {
	return bound - 1 + std::exp(std::log(one_sided_alpha_of_Z(c)) / sample_size);
}
std::pair<double,double> over_Z(double p0, uint32_t sample_size, CONF_PRE c) {
	double z = one_sided_Z(c);
	double cc = z * sqrt(p0 * (1 - p0) / sample_size);
	return { p0 - cc,p0 + cc };
}
struct PliTreeNode;
struct PliTreeNodeWithPrefix {
	PliTreeNode* node;
	Fd::bs wholeprefix;//完整前缀
};
class PliTreeNode :public Fd::DictTreeNode_p<PliTreeNode*> {
	friend class PliTree;
public:
	void getLevelInner(uint32_t levnumber, std::vector<PliTreeNodeWithPrefix>& container, Fd::bs nowprefix) {
		if (lhs_node != Fd::EMPTY_MARK)nowprefix.set(lhs_node);
		if (levnumber == 0) {
			container.push_back({ this,nowprefix });
			return;
		}
		for (auto& child : children) {
			if (child)child->getLevelInner(levnumber - 1, container, nowprefix);
		}
	}
	bool should_caculate(uint32_t sub_node_size,uint32_t pli_repeated_size,Fd::PreProcessor::PreProcessrel& prel) {
		static std::random_device rd;
		static std::mt19937 rng{rd()};
		double p = (double)(pli_repeated_size + 1) / (prel.rec_size + 1);
		std::bernoulli_distribution coin(p);
		return coin(rng) && sub_node_size > 10 && pli_repeated_size > 1e1;
	}
	//第一个返回pli，第二个返回孩子树需要删除的节点个数
	std::pair<Fd::PliClass*,uint32_t> getPliInner(
		Fd::OneHotBsSet& lhs,
		Fd::PreProcessor::PreProcessrel& prel,
		Fd::bs wrap_lhs,
		uint32_t view_i,
		Fd::PliClass* nearest_pli_struct,
		Fd::bs nearest_pli) {
		
		uint32_t return_sub_node_size_ = 0;
		if (plimark.any()) {//只要有，他一定是一个更接近的结果
			nearest_pli = plimark;
			nearest_pli_struct = pli;
		}
		
		if (lhs_node != Fd::EMPTY_MARK)wrap_lhs.set(lhs_node);
		
		if(view_i == lhs.view_vec.size()){
			//既然这个都算了，所以还是存储一次
			return_sub_node_size_ = sub_node_size;
			auto plirel = Fd::PointMulti()(nearest_pli_struct, wrap_lhs & (~nearest_pli), prel,true);
			pli = plirel;
			if (return_sub_node_size_ > sub_node_size)sub_node_size = 0;
			else sub_node_size -= return_sub_node_size_;
			
			return { plirel,return_sub_node_size_ };
		}

		Fd::bs next_nearest_pli = nearest_pli;
		if (plimark!=wrap_lhs&&should_caculate(sub_node_size,nearest_pli_struct->reapeated_cnt(),prel)) {
			return_sub_node_size_ = sub_node_size;//主要是为了告诉前面的节点别算了，后面已经有更好的结果了
			//global_storage.insert({ wrap_lhs, Fd::PointMulti()(global_storage.at(nearest_pli), wrap_lhs & (~nearest_pli), prel,true) });
			pli = Fd::PointMulti()(nearest_pli_struct, wrap_lhs & (~nearest_pli), prel, true);
			next_nearest_pli = wrap_lhs;
			nearest_pli_struct = pli;
		}
		auto& child = children[offset_idx(lhs.view_vec[view_i])];
		if (!child) {
			child = new PliTreeNode(lhs.view_vec[view_i], nearest_pli, 0);
			child->pli = pli;
			child->children.resize(child->get_size(prel.attri_size), nullptr);
		}
		auto child_rel = child->getPliInner(lhs, prel, wrap_lhs, view_i + 1, nearest_pli_struct ,next_nearest_pli);
		return_sub_node_size_ = std::max(return_sub_node_size_, child_rel.second);
		
		if (return_sub_node_size_ > sub_node_size)sub_node_size = 0;
		else sub_node_size -= return_sub_node_size_;

		return { child_rel.first,return_sub_node_size_ };
	}
public:
	int32_t sub_node_size = 0;
	Fd::PliClass* pli;
	Fd::bs rhsmark; //rhs end 0&1->not 0&0->maybe not 1&0->maybe yes 1&1->yes
	Fd::bs plimark; //用于指向上一个可用的pli
	PliTreeNode() :DictTreeNode_p{ Fd::EMPTY_MARK }, plimark{ 0 }, sub_node_size{ 0 }, pli{nullptr} {};
	PliTreeNode(uint32_t lhs_node_, Fd::bs pli, int32_t origin_size) :
		DictTreeNode_p{ lhs_node_ }, plimark{ pli }, sub_node_size{ origin_size } {
	};
	void getChildren(Fd::bs wholeprefix, std::vector<PliTreeNodeWithPrefix>& container) {
		for (auto& child : children) {
			if (child) {
				wholeprefix.set(child->lhs_node);
				container.push_back({ child,wholeprefix });
				wholeprefix.reset(child->lhs_node);
			}
		}
	}
};

std::vector<std::string> Colreader(std::string filename) {
	std::ifstream ifs(filename);
	std::vector<std::string> columns;
	if (!ifs) {
		std::cout << "file err:" << filename << "\n";
		return {};
	}
	while (std::getline(ifs, filename)) {
		std::string s;
		for (auto& c : filename) {
			if (c == ' ' || c == '\t')continue;
			else s.push_back(c);
		}
		columns.push_back(s);
	}
	return columns;
}

class PliTree {
private:
	Fd::Context* context;
	Fd::OneHotBsSet bsset_;
	PliTreeNode* root;
public:
	PliTree(Fd::Context* context_,Fd::PreProcessor::PreProcessrel& prel) {
		root = new PliTreeNode();
		context = context_;
		bsset_.reserve(context_->attri_size_);
		for (uint32_t i = root->children.size(); i < context_->attri_size_; ++i) {
			Fd::bs lhs; lhs.set(i);
			root->children.push_back(new PliTreeNode(i, lhs, 0));
			auto& newnode = root->children.back();
			newnode->pli = &prel.plis[i];
			newnode->children.resize(newnode->get_size(context_->attri_size_), nullptr);
		}
	}
	void getLevel(uint32_t levnumber, std::vector<PliTreeNodeWithPrefix>& container) {
		root->getLevelInner(levnumber, container, 0);
	}
	void getNextLevel(std::vector<PliTreeNodeWithPrefix>& currentLevel, std::vector<PliTreeNodeWithPrefix>& nextLevel) {
		for (auto& wrapnode : currentLevel) {//层级向下
			wrapnode.node->getChildren(wrapnode.wholeprefix, nextLevel);
		}
	}
	Fd::PliClass* getPli(Fd::bs lhs,Fd::PreProcessor::PreProcessrel& prel) {
		uint32_t maximum_sub_size = root->sub_node_size;
		if (lhs.none()) {
			return nullptr;//祈祷吧
		}
		bsset_.set(lhs);
		auto child_rel = root->getPliInner(bsset_, prel , 0, 0, nullptr ,0);
		return child_rel.first;
	}
};

template <class T>
struct VecMem {
	std::vector<T> large_mem;
	std::vector<uint32_t> verid;
	VecMem() {
		verid.push_back(0);
	}
	void clear() {
		verid.clear();
		verid.push_back(0);
	}
	uint32_t get_now_id() {
		return verid.back();
	}
	void new_ver() {
		verid.push_back(verid.back());
	}
	void delete_ver() {
		verid.pop_back();
	}
	void cpy(uint32_t be, uint32_t en, uint32_t dst) {
		if (large_mem.size() - verid.back() <= (dst + en - be)) {
			large_mem.resize(large_mem.size() << 1);
		}
		std::memcpy(&large_mem[dst],&large_mem[be],(en-be)*sizeof(T));
	}
	T& ind_val(uint32_t ind,const std::pair<uint32_t, uint32_t>& scope) {
		if (ind + scope.first >= scope.second) {
			printf("panic!");
		}
		return large_mem[ind + scope.first];
	}
	std::pair<uint32_t, uint32_t> alloc(uint32_t num) {
		if (large_mem.size() - verid.back() <= num) {
			large_mem.resize(num + (large_mem.size() << 1));
		}
		std::pair<uint32_t, uint32_t> scope = { verid.back(),verid.back() + num };
		verid.back() += num;
		return scope;
	}
};
struct Candidate {
	uint32_t front_id;
	std::vector<std::pair<Fd::bs, double>> candi;
	Candidate() { front_id = 0; }
	void clear() {
		front_id = 0; candi.clear();
	}
	void clip_by_bs(Fd::bs X) {
		uint32_t j = 0;
		for (uint32_t i = 0; i < candi.size(); ++i) {
			if (i == front_id) {
				front_id = j;
			}
			if ((candi[i].first & X) != candi[i].first) {
				candi[j] = candi[i];
				j++;
			}
			//要加个count吗
		}
		candi.resize(j);
	}
	void erase(Fd::bs X) {
		auto itr = std::find_if(candi.begin(), candi.end(), [&X](std::pair<Fd::bs, double >& p1) {
			return p1.first == X;
		});
		candi.erase(itr);
	}
	void generate_next_candi_and_clip(
		Fd::bs& next,
		Candidate& next_candi,
		double& next_err) {
		uint32_t j = 0;
		for (uint32_t i = 0; i < candi.size(); ++i) {
			auto& candi_ = candi[i];
			bool not_subset = (candi_.first & ~next).any();
			bool is_supset = (next & ~candi_.first).none();
			if (i == front_id) {
				front_id = j;
			}
			if (not_subset) {
				candi[j] = std::move(candi_);
				j++;
			}
			if (is_supset) {
				next_err += candi_.second;
			}
			else {//非超集加入下层	
				next_candi.candi.push_back(candi_);
			}
		}
		candi.resize(j);
	}
	void sort_merge(Fd::bs X) {
		for (auto& bits : candi) {
			bits.first &= X;
		}
#ifdef PARALLEL_SORT
		std::sort(std::execution::par_unseq,candi.begin(), candi.end(), [](const std::pair<Fd::bs, uint64_t>& b1, const std::pair<Fd::bs, uint64_t>& b2) {
			if (b1.first.count() == b2.first.count()) {
				return Fd::bscomp()(b1.first, b2.first);
			}
			return b1.first.count() > b2.first.count();
			});
#else
		std::sort(candi.begin(), candi.end(), [](const std::pair<Fd::bs, uint64_t>& b1, const std::pair<Fd::bs, uint64_t>& b2) {
			if (b1.first.count() == b2.first.count()) {
				return Fd::bscomp()(b1.first, b2.first);
			}
			return b1.first.count() > b2.first.count();
			});
#endif
		if (candi.empty()/* || candi.front().first.none()*/) { candi.clear(); return; }
		uint32_t j = 0;
		for (uint32_t i = 1; i < candi.size(); ++i) {
			//if (candi[i].first.none())break;
			if (candi[i].first == candi[j].first)
				candi[j].second += candi[i].second;
			else {
				++j;
				candi[j] = candi[i];
			}
		}
		candi.resize(j + 1);
	}
	//Significantly reduce the subsequent rearrangement cost.
	void sort_err() {
#ifdef PARALLEL_SORT
		std::sort(std::execution::par_unseq,candi.begin(), candi.end(), [](const std::pair<Fd::bs, double>& b1, const std::pair<Fd::bs, double>& b2) {
			if (b1.first.count() == b2.first.count()) {
				return b1.second > b2.second;
			}
			return b1.first.count() > b2.first.count();
			});
#else
		std::sort(candi.begin(), candi.end(), [](const std::pair<Fd::bs, double>& b1, const std::pair<Fd::bs, double>& b2) {
			if (b1.first.count() == b2.first.count()) {
				return b1.second > b2.second;
			}
			return b1.first.count() > b2.first.count();
			});
#endif
	}
	auto pop_front() { auto rel = candi[front_id]; front_id++; return rel; }
	bool empty() const { return front_id >= candi.size(); }
};

class PliManager {
	Fd::Context* c;
	double sample_booster = 10.0;//这个肯定得改，现在还不确定怎么改
	std::unordered_map<Fd::bs, Fd::PliClass*> bs2pli;
	Fd::DictTree trie;
	std::vector<Fd::bs> container;
public:
	PliManager(Fd::Context* c_) :trie(c_->attri_size_) {
		c = c_;
	}
	void cache_pli(Fd::bs bits,Fd::PliClass* pli) {
		trie.add(bits);
		bs2pli.insert({ bits,pli });
	}
	std::pair<Fd::bs, Fd::PliClass*> get_nearest_pli(Fd::bs bits) const{
		auto nearest = trie.findNearest(bits);
		return { nearest,bs2pli.at(nearest) };
	};
	void init(Fd::PreProcessor::PreProcessrel& prel) {
		Fd::bs X;
		for (uint32_t i = 0; i < prel.attri_size; ++i) {
			X.set(i);
			bs2pli.insert({ X,&prel.plis[i]});
			trie.add(X);
			X.reset(i);
		}
		Fd::PliClass* zero_pli = new Fd::PliClass();
		zero_pli->origin_vec_.resize(c->rec_size_);
		std::iota(zero_pli->origin_vec_.begin(), zero_pli->origin_vec_.end(), 0);
		zero_pli->scopes_.push_back({ 0,zero_pli->origin_vec_.size() });
		bs2pli.insert({ 0,zero_pli });
	}
	Fd::PliClass* get(Fd::bs X) {
		auto find_itr = bs2pli.find(X);
		if (find_itr != bs2pli.end())return find_itr->second;
		return nullptr;
	}
	Fd::PliClass* get_or_create(Fd::bs X) {
		auto find_itr = bs2pli.find(X);
		if (find_itr != bs2pli.end())return find_itr->second;
		container.clear();
		trie.getGeneralandRemove(X, &container, true);
		std::sort(container.begin(), container.end(), [](Fd::bs& b1, Fd::bs& b2) {
			return b1.count() > b2.count();
			});
		Fd::bs nextX = container.front();
		Fd::PliClass* rel_pli = bs2pli.at(nextX);
		std::mt19937 rng{ std::random_device{}() };
		//std::mt19937 rng{1534};

		std::bernoulli_distribution coin;
		bool in_cache = true;
		while (nextX != X) {
			for (auto& bs : container) {
				if ((nextX | bs)!= nextX) {
					nextX |= bs;
					auto next_pli = Fd::PointMulti()(rel_pli, bs2pli.at(bs));
					if (!in_cache) {
						delete rel_pli;
					}
					if (next_pli->reapeated_cnt() > (c->rec_size_ / 20) && coin(rng)) {//仅当pli足够大的时候才有可能成为更多super的sub
						trie.add(nextX);
						bs2pli.insert({ nextX,next_pli });
						in_cache = true;
					}
					else {
						in_cache = false;
					}
					rel_pli = next_pli;
				}
			}
		}
		return rel_pli;
	}
};
struct Mergable_bits {
	uint32_t front_id;
	std::vector<Fd::bs> candi;
	Mergable_bits() { front_id = 0; }
	void clear() {
		front_id = 0; candi.clear();
	}
	void clip_by_sub_bs(Fd::bs X) {
		uint32_t j = 0;
		for (uint32_t i = 0; i < candi.size(); ++i) {
			if (i == front_id) {
				front_id = j;
			}
			if ((candi[i] & X) != X) {
				candi[j] = candi[i];
				j++;
			}
			//要加个count吗
		}
		candi.resize(j);
	}
	void clip_by_bs(Fd::bs X) {
		uint32_t j = 0;
		for (uint32_t i = 0; i < candi.size(); ++i) {
			if (i == front_id) {
				front_id = j;
			}
			if ((candi[i] & X) != candi[i]) {
				candi[j] = candi[i];
				j++;
			}
			//要加个count吗
		}
		candi.resize(j);
	}
	void shrink_bits_by_sub() {
		std::sort(candi.begin(), candi.end(),
			[](const Fd::bs& b1, const Fd::bs& b2) {
				return b1.count() < b2.count(); 
			});

		uint32_t k = 0;
		for (uint32_t i = 0; i < candi.size(); ++i) {
			Fd::bs& x = candi[i];
			bool flag = true;
			for (uint32_t j = 0; j < i; ++j) {
				Fd::bs& y = candi[j];
				if ((x & y) == y) {
					flag = false;
					break;
				}
			}
			if (flag) {
				candi[k] = x;
				++k;
			}
		}
		candi.resize(k);
	}
	void shrink_bits_by_sup() {
		std::sort(candi.begin(), candi.end(), [](const Fd::bs& b1, const Fd::bs& b2) {
			return b1.count() > b2.count();
		});
		uint32_t k = 0;
		for (uint32_t i = 0; i < candi.size(); ++i) {
			Fd::bs& x = candi[i];
			bool flag = true;
			for (uint32_t j = 0; j < i; ++j) {
				Fd::bs& y = candi[j];
				if ((x&y)==x) {
					flag = false;
					break;
				};
			}
			if (flag) {
				candi[k] = x; k++;
			}
		}
		candi.resize(k);
	}
	void sort_merge(Fd::bs X) {
		for (auto& bits : candi) {
			bits &= X;
		}
#ifdef PARALLEL_SORT
		std::sort(std::execution::par_unseq,candi.begin(), candi.end(), [](const Fd::bs& b1, const Fd::bs& b2) {
			if (b1.count() == b2.count()) {
				return Fd::bscomp()(b1, b2);
			}
			return b1.count() > b2.count();
			});
#else
		std::sort(candi.begin(), candi.end(), [](const Fd::bs& b1, const Fd::bs& b2) {
			if (b1.count() == b2.count()) {
				return Fd::bscomp()(b1, b2);
			}
			return b1.count() > b2.count();
			});
#endif
		if (candi.empty() || candi.front().none()) { candi.clear(); return; }
		uint32_t j = 0;
		for (uint32_t i = 1; i < candi.size(); ++i) {
			if (candi[i].none())break;
			if (candi[i] == candi[j])
				continue;
			else {
				++j;
				candi[j] = candi[i];
			}
		}
		candi.resize(j + 1);
	}
	auto pop_front() { auto rel = candi[front_id]; front_id++; return rel; }
	bool empty() const { return front_id >= candi.size(); }
};
struct SimpleHitFind {
	std::vector<std::vector<Fd::bs>> sup;
	std::vector<std::vector<Fd::bs>> uncov;
	std::vector<std::vector<std::vector<Fd::bs>>> critical;
	std::vector<uint32_t> peak;
	std::vector<Fd::bs> rel;
	uint32_t level_id;
	uint32_t attri_size;
	bool update_crit_uncov(Fd::bs& X,Fd::bs& V, uint32_t attri) {
		auto& next_crit = critical[level_id + 1];
		auto& next_uncov = uncov[level_id + 1];
		Fd::bs Vcopy = V;
		for (uint32_t i = 0; i < attri_size; ++i) {
			if (X[i]) {
				for (auto& crit : critical[level_id][i]) {
					if (!crit[attri]) {
						next_crit[i].push_back(crit);
						Vcopy &= next_crit[i].back();
					}
				}
				if (next_crit[i].empty())return false;
			}
		}
		for (auto& ucov : uncov[level_id]) {
			if (ucov[attri]) {
				next_crit[attri].push_back(ucov);
				Vcopy &= next_crit[attri].back();
			}
			else {
				next_uncov.push_back(ucov);
			}
		}
		V &= ~Vcopy;
		X.set(attri);
		return true;
	}
	void recov_crit_uncov(Fd::bs& X,uint32_t attri) {
		for (auto& crit : critical[level_id + 1]) {
			crit.clear();
		}
		uncov[level_id + 1].clear();
		X.reset(attri);
	}
	void find_cov_inner(Fd::bs X, Fd::bs V) {
		Fd::bs first_uncov = uncov[level_id].front();
		for (auto& i : peak) {
			if (V[i] && first_uncov[i]) {
				V.reset(i);
				auto Vcopy = V;
				if (!update_crit_uncov(X, Vcopy, i)) {
					recov_crit_uncov(X, i);
					continue;
				}
				if (uncov[level_id + 1].empty()) {
					rel.push_back(X);
					recov_crit_uncov(X, i);
					continue;
				}
				else {
					level_id++;
					find_cov_inner(X, Vcopy);
					level_id--;
				}
				recov_crit_uncov(X, i);
			}
		}
	}
	void find_cov(std::vector<Fd::bs>& bitsets, Fd::bs peak_) {
		uncov[0].clear();
		peak.clear();
		for (auto& crit : critical[0]) {
			crit.clear();
		}
		rel.clear();
		level_id = 0;
		for (auto& bits : bitsets) {
			uncov[0].push_back(~bits);
		}
		std::sort(uncov[0].begin(), uncov[0].end(), [](auto& b1, auto& b2) {return b1.count() < b2.count(); });
		for (uint32_t i = 0; i < attri_size; ++i) {
			if (peak_[i])peak.push_back(i);
		}
		if (uncov[0].empty()) {
			rel.push_back(0);
			return;
		}
		find_cov_inner(0,Fd::bs().set());
	}
	void init(uint32_t attri_size_) {
		uncov.resize(attri_size_);
		critical.resize(attri_size_);
		for (auto& crit : critical) {
			crit.resize(attri_size_);
		}
		level_id = 0;
		attri_size = attri_size_;
	}
};
struct MultiCandidate {
	uint32_t front_id;
	struct CandiUnit {
		Fd::bs candibs;
		std::pair<uint32_t, uint32_t> cnt_id;
	};
	std::vector<CandiUnit> candi;
	MultiCandidate() { front_id = 0; }
	void clear() {
		front_id = 0; candi.clear();
	}
	//由于所有的探索空间终止而终止
	void clip_by_bs(Fd::bs X) {
		uint32_t j = 0;
		for (uint32_t i = 0; i < candi.size(); ++i) {
			if (i == front_id) {
				front_id = j;
			}
			if ((candi[i].candibs & X) != candi[i].candibs) {
				candi[j] = std::move(candi[i]);
				j++;
			}
			//要加个count吗
		}
		candi.resize(j);
	}
	void sort_err(std::vector<uint32_t>& Yind, VecMem<double>& vm) {
#ifdef PARALLEL_SORT
		std::sort(std::execution::par_unseq,candi.begin(), candi.end(), [&Yind, &vm](const MultiCandidate::CandiUnit& b1, const MultiCandidate::CandiUnit& b2) {
			if (b1.candibs.count() == b2.candibs.count()) {
				double bc1 = 0, bc2 = 0;
				for (auto& ind : Yind) {
					bc1 += vm.ind_val(ind, b1.cnt_id);
					bc2 += vm.ind_val(ind, b2.cnt_id);
				}
				return bc1 > bc2;
			}
			return b1.candibs.count() > b2.candibs.count();
			});
#else
		std::sort(candi.begin(), candi.end(), [&Yind, &vm](const MultiCandidate::CandiUnit& b1, const MultiCandidate::CandiUnit& b2) {
			if (b1.candibs.count() == b2.candibs.count()) {
				double bc1 = 0, bc2 = 0;
				for (auto& ind : Yind) {
					bc1 += vm.ind_val(ind, b1.cnt_id);
					bc2 += vm.ind_val(ind, b2.cnt_id);
				}
				return bc1 > bc2;
			}
			return b1.candibs.count() > b2.candibs.count();
			});
#endif
	}
	void generate_next_candi_and_clip(
		uint32_t attri_size,
		Fd::bs& next,
		MultiCandidate& next_candi,
		std::vector<double>& next_err,
		std::vector<uint32_t>&cur_Yind,
		VecMem<double>&tmp_vm) {
		uint32_t j = 0;
		for (uint32_t i = 0; i < candi.size(); ++i) {
			auto& candi_ = candi[i];
			bool not_subset = (candi_.candibs & ~next).any();
			bool is_supset = (next & ~candi_.candibs).none();
			if (i == front_id) {
				front_id = j;
			}
			if(not_subset){
				candi[j] = std::move(candi_);
				j++;
			}
			if(is_supset){
				for (auto& ind : cur_Yind) {
					next_err[ind] += tmp_vm.ind_val(ind, candi_.cnt_id);//candi.cnt[ind]
				}
			}
			else {//非超集加入下层	
				next_candi.candi.push_back({ candi_.candibs , tmp_vm.alloc(attri_size + 1) });
				tmp_vm.cpy(candi_.cnt_id.first, candi_.cnt_id.second, next_candi.candi.back().cnt_id.first);
			}
		}
		candi.resize(j);
	}
	void sort_merge(Fd::bs X, std::vector<uint32_t>& Yind, VecMem<double>& vm) {
		for (auto& bits : candi) {
			bits.candibs &= X;
		}
#ifdef PARALLEL_SORT
		std::sort(std::execution::par_unseq,candi.begin(), candi.end(), [](const MultiCandidate::CandiUnit& b1, const MultiCandidate::CandiUnit& b2) {
			if (b1.candibs.count() == b2.candibs.count()) {
				return Fd::bscomp()(b1.candibs, b2.candibs);
			}
			return b1.candibs.count() > b2.candibs.count();
			});
#else
		std::sort(candi.begin(), candi.end(), [](const MultiCandidate::CandiUnit& b1, const MultiCandidate::CandiUnit& b2) {
			if (b1.candibs.count() == b2.candibs.count()) {
				return Fd::bscomp()(b1.candibs, b2.candibs);
			}
			return b1.candibs.count() > b2.candibs.count();
			});
#endif
		if (candi.empty() || candi.front().candibs.none()) { candi.clear(); return; }
		uint32_t j = 0;
		for (uint32_t i = 1; i < candi.size(); ++i) {
			if (candi[i].candibs.none())break;
			if (candi[i].candibs == candi[j].candibs) {
				for (auto& ind : Yind) {
					vm.ind_val(ind, candi[j].cnt_id) += vm.ind_val(ind, candi[i].cnt_id);
					//candi[j].cnt[ind] += candi[i].cnt[ind];`
				}
			}
			else {
				++j;
				candi[j] = std::move(candi[i]);
			}
		}
		candi.resize(j + 1);
	}
	MultiCandidate::CandiUnit pop_front() { auto& rel = candi[front_id]; front_id++; return rel; }
	bool empty() const { return front_id >= candi.size(); }
};
