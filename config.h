#pragma once
#include <unordered_map>
#include <sstream>
#include <iostream>
#include <fstream>
#include <iomanip>
#include <time.h>
#include <chrono>
namespace FdCommon {
	//default param
	namespace PreProcessorConfig {
		const std::string name = "PreProcessorConfig";
		static long long COLUMN_SIZE = -1;
		static bool EN_SORT = true;
		static bool EN_RANDOM = true;
	}
	namespace SamplerConfig {
		const std::string name = "SamplerConfig";
		static std::string SAMPLER = "";
		static double SAMPLE_EFFI = 0.001f;
		static uint64_t maximum_sample_size = 4e5;
		static uint64_t FIXED_SAMPLE = 0;
		static uint64_t SEED = 42;// fixed random seed for reproducibility
	}
	namespace InductorConfig {
		const std::string name = "InductorConfig";
		static std::string INDUCTOR = "";
		static uint32_t SIGNIFICANCE = 13;//13 N9 //16 NB
		static uint32_t REFINER_BOUND = 13;//,N0//13,N9
		static double THRESHOLD = 0.01;
		static bool REFINER_ENABLED = true;
		static bool DUMP_MAXIMAL_NON_AFD = false;
	}
	namespace PluginConfig {
		const std::string name = "PluginConfig";
		static bool NULL_RECOGNIZE = true;
	}
	namespace FileConfig {
		const std::string name = "FileConfig";
		static bool HASHEAD = false;
		
		static std::string SOTA_OUTFILE_PATH = "";
		static std::string HYPERAFD_OUTFILE_PATH = "";

		static bool ENCODE = true;
		static std::string ENCODE_FILE_PATH = "./encode_data.csv";
		static std::string FILE_NAME = "";
		static std::string FILE_PREFIX = "";
		static char SPLIT = ',';
		static char BRACKET = ' ';
		static char TRANS = ' ';
		static uint32_t MAX_COLS = 0;
		static uint32_t MAX_ROWS = 0;
		static std::string COLUMN_NAMES_FILE = "";
	}
}