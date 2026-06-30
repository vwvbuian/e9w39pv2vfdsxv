#pragma once
#include "FuncOnPreProcessor.h"
#include "config.h"
#include <queue>
#include <unordered_set>
#include <set>
#include <omp.h>
namespace Fd {
	using namespace FdCommon;
	class SamplerAbstract :public ProcessorAbstract {
	public:
		SamplerAbstract(std::string name, Context* context) :ProcessorAbstract(name, context) {}
		struct SampleRel {
			std::unordered_set<bs>oldNonFds;
			std::unordered_set<bs>newNonFds;
			std::unordered_map<bs, uint64_t> bitskvs;
		};
		//virtual void sample(PreProcessor::PreProcessrel& prel) = 0;
		Fd::bs match_inline(PreProcessor::PreProcessrel& rel, uint32_t rid1, uint32_t rid2, bool getdiff) {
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
		SampleRel rel;
		SampleRel& getrel() {
			return rel;
		}
	};
	
	class FullSampler :public SamplerAbstract {
	public:
		FullSampler(Context* context) :SamplerAbstract("FullSampler", context) {}
		void sample(PreProcessor::PreProcessrel& prel) {
			size_t cnt = 0;
			for (uint32_t i = 0; i < prel.rec_size; ++i) {
				//if(i%1000==0)printf("\r%d/%d", i, prel.rec_size);
				for (uint32_t j = i + 1; j < prel.rec_size; ++j) {
					auto bs = match_inline(prel, i, j, context_->issuperGraph_);
					rel.newNonFds.insert(bs);
					rel.bitskvs[bs]++;
				}
			}
		}
	};
	class RandomSampler : public SamplerAbstract {
	public:
		RandomSampler(Context* context) :SamplerAbstract("RandomSampler", context) {}
		uint64_t __sample(PreProcessor::PreProcessrel& prel, uint32_t sample_size, bool limit_agrs) {
			rel.bitskvs.reserve(5000);
			uint64_t cnt = 0;
			std::random_device rd;
			std::mt19937 gen(1991);//1991
			//std::mt19937 gen(rd());
			std::uniform_int_distribution<uint32_t> dis(0, prel.rec_size - 1);
			for (uint32_t i = 0; i < sample_size; ++i) {
				uint32_t a = dis(gen);
				uint32_t b = dis(gen);
				if (a == b)continue;
				cnt++;
				auto mrel = match_inline(prel, a, b, context_->issuperGraph_);
				rel.bitskvs[mrel]++;
				//small dataset detect
				if (limit_agrs && cnt >= 2e6 && (double)cnt / rel.bitskvs.size() > 50) {
					std::cout << "break for small";
					break;
				}
				//big dataset detect
				if (limit_agrs && rel.bitskvs.size() > 4e5) {
					std::cout << "break for big";
					break;
				}
			}
			return cnt;
		}
	};
}