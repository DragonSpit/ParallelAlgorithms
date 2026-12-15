// TODO: Add parameter validation to all public functions.
#ifndef _RadixSortQuantilePartitionParallel_h
#define _RadixSortQuantilePartitionParallel_h

// TBB-only implementation
#include "tbb/tbb.h"
#include <tbb/parallel_invoke.h>

#include "InsertionSort.h"
#include "BinarySearch.h"
#include "Configuration.h"

#include <iostream>
#include <algorithm>
#include <chrono>
#include <iostream>
#include <random>
#include <ratio>
#include <vector>
#include <execution>
#include <thread>

using std::chrono::duration;
using std::chrono::duration_cast;
using std::chrono::high_resolution_clock;
using std::milli;

#include "RadixSortLSD.h"
#include "HistogramParallel.h"
#include "RadixSelectAndPartitionParallel.h"

using namespace tbb;

namespace ParallelAlgorithms
{
	inline void SortQuantileAndPartitionRadixNotInPlacePar(unsigned* a, size_t a_size, size_t numPartitions, size_t parallelThreshold = 64 * 1024)
	{
		const size_t Threshold = 100;	// Threshold of when to switch to using Insertion Sort
		const unsigned long PowerOfTwoRadix = 256;
		const unsigned long Log2ofPowerOfTwoRadix = 8;

		unsigned* intermediateBuffer = new unsigned[a_size];		// this allocation does slow things down a bit. If we want even faster, then pass "b" in as an argument

		// Partition the array into numPartitions parts.
		double k_interval = a_size / (double)numPartitions;
		size_t* k_integers = new size_t[numPartitions - 1];
		for (int i = 0; i < numPartitions - 1; i++)
			k_integers[i] = (size_t)std::round((i + 1) * k_interval);

		int shiftRightAmount = (sizeof(unsigned) * 8) - Log2ofPowerOfTwoRadix;

		ParallelAlgorithms::SelectionAndPartitionRadixStableNotInPlaceMsdUIntInner_MSD_Par<PowerOfTwoRadix, Log2ofPowerOfTwoRadix>(a, 0, a_size, intermediateBuffer, shiftRightAmount, k_integers, 0, numPartitions - 1, parallelThreshold);

		// may return 0 when not able to detect
		auto processor_count = std::thread::hardware_concurrency();
		//printf("Number of cores = %u \n", processor_count);
		processor_count *= 4;									// Increase the number of cores to split array into more pieces than cores, which increases performance

		if ((processor_count > 0) && (parallelThreshold * processor_count) < a_size)
			parallelThreshold = a_size / processor_count;

		// The beauty of using template arguments instead of function parameters for the Threshold and Log2ofPowerOfTwoRadix is
		// they are not pushed on the stack and are treated as constants, but local.
		if (a_size >= Threshold)
			SortRadixInnerPar< PowerOfTwoRadix, Log2ofPowerOfTwoRadix >(a, intermediateBuffer, a_size, parallelThreshold);
		else
			insertionSortSimilarToSTLnoSelfAssignment(a, a_size);

		delete[] intermediateBuffer;
	}

}

#endif