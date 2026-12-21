#!/bin/bash
F=/mnt/d/project/Fd/Project1/sampler.h
sed -i 's|if (Fd::SamplerConfig::FIXED_SAMPLE != 0 && cnt == Fd::SamplerConfig::FIXED_SAMPLE)break;|//if (cnt == Fd::SamplerConfig::FIXED_SAMPLE)break;|' "$F"
sed -i 's|if (limit_agrs && Fd::SamplerConfig::FIXED_SAMPLE == 0 && cnt >= 2e6|if (limit_agrs \&\& cnt >= 2e6|' "$F"
sed -i 's|if (limit_agrs && Fd::SamplerConfig::FIXED_SAMPLE == 0 && rel.bitskvs.size() > Fd::SamplerConfig::maximum_sample_size)|if (limit_agrs \&\& rel.bitskvs.size() > Fd::SamplerConfig::maximum_sample_size)|' "$F"
echo "FIXED_SAMPLE disabled (adaptive restored)"
