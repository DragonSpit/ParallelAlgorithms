// TODO: Add parameter validation to all public functions.
#ifndef _RadixSelectAndPartitionParallel_h
#define _RadixSelectAndPartitionParallel_h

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
#include "Histogram.h"
#include "HistogramParallel.h"
#include "RadixSortLsdParallel.h"

using namespace tbb;

namespace ParallelAlgorithms
{
    // Only the not-most significant digits are processed by this function.
    template< unsigned long PowerOfTwoRadix, unsigned long Log2ofPowerOfTwoRadix >
    inline static void SelectionAndPartitionRadixStableNotInPlaceMsdUIntInner_NotMSD_Par(unsigned* input_array, size_t first, size_t length, unsigned* output_array, int shiftRightAmount, size_t* k, size_t kStart, size_t kLength,
        size_t threshold = 1024, size_t ParallelWorkQuantum = 64 * 1024)
    {
        if (length < threshold)
        {
            merge_sort(input_array, first, first + length - 1, output_array);
            std::copy(output_array + first, output_array + first + length, input_array + first);
            return;
        }
        size_t last = first + length - 1;
#if 1
        // Sequential implementation
        const unsigned bitMask = PowerOfTwoRadix - 1;

		size_t* count = HistogramOneByteComponent(input_array, first, last + 1, shiftRightAmount);  // l is inclusive and r is exclusive

        size_t* startOfBin = new size_t[PowerOfTwoRadix + 1];
        size_t*   endOfBin = new size_t[PowerOfTwoRadix];
        startOfBin[0] = endOfBin[0] = first; startOfBin[PowerOfTwoRadix] = -1;         // sentinel
        for (int i = 1; i < PowerOfTwoRadix; i++)
            startOfBin[i] = endOfBin[i] = startOfBin[i - 1] + count[i - 1];

        for (size_t current = first; current <= last; current++)   // Permute
        {
            output_array[endOfBin[(input_array[current] >> shiftRightAmount) & bitMask]++] = input_array[current];
        }
#else
        // Parallel implementation (does not work yet)
        uint digit = (uint)(shiftRightAmount / 8);
        uint bitMask = (uint)(PowerOfTwoRadix - 1) << (int)(digit * 8);  // bitMask for the most significant byte
        uint[][] startOfBinQuanta = SortRadixBasedOnOneDigitPar(input_array, digit, bitMask, shiftRightAmount, output_array, ParallelWorkQuantum);  // uses bitMask followed by shiftRight operation
        // Compute startOfBin and endOfBin.
        var startOfBin = new int[PowerOfTwoRadix + 1];
        var endOfBin = new int[PowerOfTwoRadix];
        // Compute startOfBin and endOfBin from startOfBinQuanta, which contains the starting index of each quanta within each bin - i.e. startOfBin[i] = startOfBinQuanta[0][i] - i.e. starting of quanta 0 within each bin.
        for (int b = 0; b < startOfBinQuanta[0].Length; b++)
            startOfBin[b] = (int)startOfBinQuanta[0][b];
        startOfBin[PowerOfTwoRadix] = -1;         // sentinel
        for (int b = 0; b < (startOfBinQuanta[0].Length - 1); b++)
            endOfBin[b] = (int)startOfBinQuanta[0][b + 1];
        endOfBin[PowerOfTwoRadix - 1] = last + 1;  // endOfBin for the last bin is exclusive, so it is set to last + 1
        //for (int i = 0; i < PowerOfTwoRadix; i++)
        //    Console.WriteLine("Parallel: startOfBin[{0}] = {1}, endOfBin[{0}] = {2}", i, startOfBin[i], endOfBin[i]);
#endif
        std::copy(output_array + first, output_array + first + length, input_array + first);

        if (shiftRightAmount > 0)          // end recursion when all the bits have been processes
        {
            if (shiftRightAmount >= Log2ofPowerOfTwoRadix) shiftRightAmount -= Log2ofPowerOfTwoRadix;
            else shiftRightAmount = 0;

            for (size_t bin = 0, kIndex = kStart; bin < PowerOfTwoRadix && kIndex < (kStart + kLength); bin++)
            {
                // Recurse only into a bin which contains one or more of the k[] elements
                if (startOfBin[bin] <= endOfBin[bin] && k[kIndex] >= startOfBin[bin] && k[kIndex] < endOfBin[bin])
                {
                    size_t kNewStart = kIndex++;
                    size_t kNewLength = 1; // at least one of the k[] elements is in this bin. Determine if more k[] element are in this bin, and pass them into the recursive call for this bin.
                    for (; kIndex < (kStart + kLength); kIndex++)
                    {
                        if (k[kIndex] >= startOfBin[bin] && k[kIndex] < endOfBin[bin])
                            kNewLength++;
                        else break;
                    }
                    SelectionAndPartitionRadixStableNotInPlaceMsdUIntInner_NotMSD_Par<PowerOfTwoRadix, Log2ofPowerOfTwoRadix>(input_array, startOfBin[bin], endOfBin[bin] - startOfBin[bin], output_array, shiftRightAmount, k, kNewStart, kNewLength);  // output stays in the output_array for the rest of the recursion
                }
            }
        }
    }

    template< unsigned long PowerOfTwoRadix, unsigned long Log2ofPowerOfTwoRadix >
    inline static void SelectionAndPartitionRadixStableNotInPlaceMsdUIntInner_MSD_Par(unsigned* input_array, size_t first, size_t length, unsigned* output_array, int shiftRightAmount,
		size_t* k, size_t kStart, size_t kLength, size_t parallelThreshold = 1024, size_t ParallelWorkQuantum = 256 * 1024)
	{
        if (length < parallelThreshold)
        {
            merge_sort(input_array, first, first + length - 1, output_array);
            return;
        }
        size_t last = first + length - 1;

#if false
        // Sequential implementation
        unsigned bitMask = PowerOfTwoRadix - 1;

		size_t* count = HistogramOneByteComponent(input_array, first, last + 1, shiftRightAmount); // l is inclusive and r is exclusive

        size_t* startOfBin = new size_t[PowerOfTwoRadix + 1];
        size_t*   endOfBin = new size_t[PowerOfTwoRadix];
        startOfBin[0] = endOfBin[0] = first; startOfBin[PowerOfTwoRadix] = -1;         // sentinel
        for (int i = 1; i < PowerOfTwoRadix; i++)
            startOfBin[i] = endOfBin[i] = startOfBin[i - 1] + count[i - 1];

        for (size_t current = first; current <= last; current++)   // Permute
        {
            output_array[endOfBin[(input_array[current] >> shiftRightAmount) & bitMask]++] = input_array[current];
        }
#else
        // Parallel implementation
        unsigned digit = sizeof(unsigned) - 1;
        unsigned bitMask = (unsigned)(PowerOfTwoRadix - 1) << (int)(digit * 8);  // bitMask for the most significant byte
        size_t quanta = (length % ParallelWorkQuantum) == 0 ? length / ParallelWorkQuantum
                                                            : length / ParallelWorkQuantum + 1;
        size_t** startOfBinQuanta = ParallelAlgorithms::SortRadixBasedOnOneDigitPar<PowerOfTwoRadix, Log2ofPowerOfTwoRadix>(input_array, output_array, first, length, bitMask, shiftRightAmount, digit, quanta, ParallelWorkQuantum);  // uses bitMask followed by shiftRight operation
        // Compute startOfBin and endOfBin.
		const size_t numberOfBins = PowerOfTwoRadix;
        size_t* startOfBin = new size_t[numberOfBins + 1];
        size_t* endOfBin   = new size_t[numberOfBins];
        // Compute startOfBin and endOfBin from startOfBinQuanta, which contains the starting index of each quanta within each bin - i.e. startOfBin[i] = startOfBinQuanta[0][i] - i.e. starting of quanta 0 within each bin.
        for (int b = 0; b < numberOfBins; b++)
            startOfBin[b] = startOfBinQuanta[0][b];
        startOfBin[numberOfBins] = -1;         // sentinel
        for (int b = 0; b < (numberOfBins - 1); b++)
            endOfBin[b] = startOfBinQuanta[0][b + 1];
        endOfBin[numberOfBins - 1] = last + 1;  // endOfBin for the last bin is exclusive, so it is set to last + 1
#endif
#if false
        // Sequential implementation
        for (size_t bin = 0, kIndex = kStart; bin < PowerOfTwoRadix && kIndex < (kStart + kLength); bin++)
        {
            // Recurse only into a bin which contains one or more of the k[] elements
            if (startOfBin[bin] <= endOfBin[bin] && k[kIndex] >= startOfBin[bin] && k[kIndex] < endOfBin[bin])
            {
                size_t kNewStart = kIndex++;
                size_t kNewLength = 1; // at least one of the k[] elements is in this bin. Determine if more k[] element are in this bin, and pass them into the recursive call for this bin.
                for (; kIndex < (kStart + kLength); kIndex++)
                {
                    if (k[kIndex] >= startOfBin[bin] && k[kIndex] < endOfBin[bin])
                        kNewLength++;
                    else break;
                }
                SelectionAndPartitionRadixStableNotInPlaceMsdUIntInner_NotMSD_Par<PowerOfTwoRadix, Log2ofPowerOfTwoRadix>(output_array, startOfBin[bin], endOfBin[bin] - startOfBin[bin], input_array, shiftRightAmount, k, kNewStart, kNewLength);  // output stays in the output_array for the rest of the recursion
            }
        }
#else
#if defined(USE_PPL)
        Concurrency::task_group g;
#else
        tbb::task_group g;
#endif
        //const auto startTime_1 = high_resolution_clock::now();
        for (size_t bin = 0, kIndex = kStart; bin < PowerOfTwoRadix && kIndex < (kStart + kLength); bin++)
        {
            // Recurse only into a bin which contains one or more of the k[] elements
            if (startOfBin[bin] <= endOfBin[bin] && k[kIndex] >= startOfBin[bin] && k[kIndex] < endOfBin[bin])
            {
                size_t kNewStart = kIndex++;
                size_t kNewLength = 1; // at least one of the k[] elements is in this bin. Determine if more k[] element are in this bin, and pass them into the recursive call for this bin.
                for (; kIndex < (kStart + kLength); kIndex++)
                {
                    if (k[kIndex] >= startOfBin[bin] && k[kIndex] < endOfBin[bin])
                        kNewLength++;
                    else break;
                }
                size_t length = endOfBin[bin] - startOfBin[bin];

                g.run([=] {																// important to not pass by reference, as all tasks will then get the same/last value
                    SelectionAndPartitionRadixStableNotInPlaceMsdUIntInner_NotMSD_Par<PowerOfTwoRadix, Log2ofPowerOfTwoRadix>(output_array, startOfBin[bin], length, input_array, shiftRightAmount, k, kNewStart, kNewLength);  // output stays in the output_array for the rest of the recursion
                });
            }
        }
        g.wait();
        //const auto endTime_1 = high_resolution_clock::now();
        //print_results("Parallel Radix Sort LSD/PermuteDerandomizeNew: ", startTime_1, endTime_1);
#endif
        delete[] endOfBin;
        delete[] startOfBin;
        for (size_t q = 0; q < quanta; q++)
			delete[] startOfBinQuanta[q];
		delete[] startOfBinQuanta;
	}

    // Radix Partition Sort
    // Result is returned in "a". Allocates "intermediateBuffer" array of the same size as "a" array for a temporary working buff.
    inline void SortQuantileAndPartitionNotInPlacePar(unsigned* a, size_t a_size, size_t numPartitions, size_t parallelThreshold = 64 * 1024)
    {
        const size_t Threshold = 100;	// Threshold of when to switch to using Insertion Sort
        const unsigned long PowerOfTwoRadix = 256;
        const unsigned long Log2ofPowerOfTwoRadix = 8;

		if (a_size < Threshold)
		{
            insertionSortSimilarToSTLnoSelfAssignment(a, a_size);
            return;
		}
        else
        {
            unsigned* intermediateBuffer = new unsigned[a_size];		// this allocation does slow things down a bit. If we want even faster, then pass "intermediateBuffer" in as an argument

            // Partition the array into numPartitions parts.
            double k_interval = a_size / (double)numPartitions;
            size_t* k_integers = new size_t[numPartitions - 1];
            for (size_t i = 0; i < (numPartitions - 1); i++)
            {
                k_integers[i] = (size_t)std::round((i + 1) * k_interval);
				//std::cout << "k_integers[" << i << "] = " << k_integers[i] << std::endl;
            }

            int shiftRightAmount = (sizeof(unsigned) * 8) - Log2ofPowerOfTwoRadix;

            SelectionAndPartitionRadixStableNotInPlaceMsdUIntInner_MSD_Par<PowerOfTwoRadix, Log2ofPowerOfTwoRadix>(a, 0, a_size, intermediateBuffer, shiftRightAmount,
                k_integers, 0, numPartitions - 1, parallelThreshold, 256 * 1024);   // output will be in the intermediateBuffer
#if false
            // Sequential implementation.
            for (size_t p = 0; p < numPartitions; p++)
            {
                size_t startIndex = (size_t)std::round(p * k_interval);
                size_t   endIndex = (size_t)std::round((p + 1) * k_interval);
                RadixSortLSDPowerOf2Radix_unsigned_TwoPhase(intermediateBuffer, a, startIndex, endIndex - startIndex);
            }
            std::copy(intermediateBuffer, intermediateBuffer + a_size, a);
#else
#if defined(USE_PPL)
            Concurrency::task_group g;
#else
            tbb::task_group g;
#endif
            for (size_t p = 0; p < numPartitions; p++)
            {
                size_t startIndex = (size_t)std::round( p      * k_interval);
                size_t   endIndex = (size_t)std::round((p + 1) * k_interval);
                g.run([=] {																// important to not pass by reference, as all tasks will then get the same/last value
                        RadixSortLSDPowerOf2Radix_unsigned_TwoPhase(intermediateBuffer, a, startIndex, endIndex - startIndex);  // output will be in the intermediateBuffer
                });
            }
            g.wait();

			std::copy(intermediateBuffer, intermediateBuffer + a_size, a);
#endif
            delete[] intermediateBuffer;
        }
    }
}
#endif