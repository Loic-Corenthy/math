#include "large/MatrixLarge.hpp"

#include "Helper.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_template_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#ifdef AVX_ENABLED_ON_CPU
#include <immintrin.h>
#endif

#include <print>
#include <random>

namespace LCNS::large
{
    struct MatrixLargeTestAccess
    {
        template <Coordinate coordinate, unsigned int rows, unsigned int cols>
        static constexpr auto& coeffs(MatrixLarge<coordinate, rows, cols>& mat)
        {
            // Just return the array of coefficients
            return mat._coeff;
        }

        template <Coordinate coordinate, unsigned int rows, unsigned int cols>
        static constexpr unsigned int paddedCols(const MatrixLarge<coordinate, rows, cols>& mat)
        { return mat._numPaddedCols(); }

        template <Coordinate coordinate, unsigned int rows, unsigned int cols>
        static constexpr unsigned int numElementsPerBlock(const MatrixLarge<coordinate, rows, cols>& mat)
        { return mat._numElementsPerBlock(); }

        template <Coordinate coordinate, unsigned int rows, unsigned int cols>
        static constexpr unsigned int numBlockPerRow(const MatrixLarge<coordinate, rows, cols>& mat)
        { return mat._numBlocksPerRow(); }
    };

    using Access = MatrixLargeTestAccess;

    void matPrint(const auto& mat)
    {
        std::println("Mat");
        const auto [rows, cols] = mat.dimensions();

        for (unsigned int i{}; i < rows; ++i)
        {
            for (unsigned int j{}; j < cols; ++j)
            {
                if (j > 0)
                {
                    std::print(" ");
                }
                std::print("{:3}", mat(i, j));
            }
            std::println();
        }
    }

    void matPrintInternal(auto& mat)
    {
        std::println("Internal representation");

        const auto [rows, cols] = mat.dimensions();

        const auto paddedCols = Access::paddedCols(mat);
        auto&      coeffs     = Access::coeffs(mat);

        for (unsigned int i{}; i < rows; ++i)
        {
            for (unsigned int j{}; j < paddedCols; ++j)
            {
                if (j > 0)
                {
                    std::print(" ");
                }

                std::print("{:3}", coeffs.at((i * paddedCols) + j));
            }
            std::println();
        }
    }

    template <Coordinate coordinate, unsigned int rows, unsigned int cols>
    void setAllCoefficientsToOne(MatrixLarge<coordinate, rows, cols>& mat)
    {
        for (size_t i{}; i < rows; ++i)
        {
            for (size_t j{}; j < cols; ++j)
            {
                mat(i, j) = static_cast<coordinate>(1);
            }
        }
    }

    template <Coordinate coordinate, unsigned int rows, unsigned int cols>
    MatrixLarge<coordinate, rows, cols> generate_random_matrix(coordinate min, coordinate max)
    {
        MatrixLarge<coordinate, rows, cols> result;

        std::random_device rand_dev;
        std::mt19937       gen(rand_dev());

        if constexpr (std::is_integral_v<coordinate>)
        {
            std::uniform_int_distribution<> dis(min, max);

            for (unsigned int i{}; i < rows; ++i)
            {
                auto begin = result.data() + (i * Access::paddedCols(result));  // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)
                auto end   = begin + cols;                                      // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)
                std::generate(begin, end, [&]() { return static_cast<coordinate>(dis(gen)); });
            }
        }
        else
        {
            std::uniform_real_distribution<> dis(min, max);
            for (unsigned int i{}; i < rows; ++i)
            {
                auto begin = result.data() + (i * Access::paddedCols(result));  // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)
                auto end   = begin + cols;                                      // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)
                std::generate(begin, end, [&]() { return static_cast<coordinate>(dis(gen)); });
            }
        }

        return result;
    }

    std::tuple<int, int> generate_random_indices(const int maxRows, const int maxCols)
    {
        std::random_device rand_dev;
        std::mt19937       gen(rand_dev());

        std::uniform_int_distribution<> disRows(0, maxRows - 1);
        std::uniform_int_distribution<> disCols(0, maxCols - 1);

        return { disRows(gen), disCols(gen) };
    }


    TEMPLATE_TEST_CASE_SIG("Check internal matrix size",
                           "[matrixlarge][internal][size]",
                           ((Coordinate coordinate, unsigned int rows, unsigned int cols), coordinate, rows, cols),
                           (int32_t, 3, 4),
                           (int32_t, 3, 16),
                           (int32_t, 3, 25),
                           (float, 3, 5),
                           (float, 123, 16),
                           (float, 17, 25),
                           (double, 2, 7),
                           (double, 3, 8),
                           (double, 4, 20))
    {
        MatrixLarge<coordinate, rows, cols> mat;

        SECTION("Check the internal size of the array containing the coefficients")
        {
            const auto expectedSize = LCNS::precomputedSize<coordinate, rows, cols>();
            const auto name         = LCNS::type_name<coordinate>();
            std::println("For a matrix <{},{},{}>, the reserved memory is for {} elements", name, rows, cols, expectedSize);
            CHECK(Access::coeffs(mat).size() == expectedSize);
        }

        SECTION("Check invariants")
        {
            if constexpr (std::is_same_v<coordinate, int32_t> or std::is_same_v<coordinate, float>)
            {
                CHECK(Access::numElementsPerBlock(mat) == 16);
            }
            else if constexpr (std::is_same_v<coordinate, double>)
            {
                CHECK(Access::numElementsPerBlock(mat) == 8);
            }
        }
    }


    TEMPLATE_TEST_CASE_SIG("Check using load for aligned memory",
                           "[matrixlarge][internal][alignment]",
                           ((Coordinate coordinate, unsigned int rows, unsigned int cols), coordinate, rows, cols),
                           (int32_t, 3, 4),
                           (int32_t, 3, 16),
                           (int32_t, 3, 25),
                           (int64_t, 8, 5),
                           (int64_t, 8, 8),
                           (int64_t, 13, 19),
                           (float, 1, 4),
                           (float, 5, 16),
                           (float, 6, 35),
                           (double, 2, 7),
                           (double, 4, 8),
                           (double, 5, 17))
    {
        MatrixLarge<coordinate, rows, cols> mat;

        constexpr auto columnCount = Access::paddedCols(mat);
        constexpr auto blockCount  = Access::numElementsPerBlock(mat);

        std::println("Currently tested matrix:\nrows: {}\ncols: {}\npaddedCols: {}\nnum elements per block: {}", rows, cols, columnCount, blockCount);

        setAllCoefficientsToOne(mat);

        matPrint(mat);
        matPrintInternal(mat);


        SECTION("Check loading aligned memory by verifying with sum of elements as well known quantity")
        {
            coordinate sum{};

            for (size_t i{}; i < rows; ++i)
            {
                for (unsigned int j{}; j < Access::numBlockPerRow(mat); ++j)
                {
                    if constexpr (std::is_same_v<coordinate, int32_t>)
                    {
                        const __m512i chunk = _mm512_load_epi32(
                        mat.data() + ((i * columnCount) + (j * blockCount)));  // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)

                        sum += _mm512_reduce_add_epi32(chunk);
                    }
                    if constexpr (std::is_same_v<coordinate, int64_t>)
                    {
                        const __m512i chunk = _mm512_load_epi64(
                        mat.data() + ((i * columnCount) + (j * blockCount)));  // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)

                        sum += _mm512_reduce_add_epi64(chunk);
                    }
                    else if constexpr (std::is_same_v<coordinate, float>)
                    {
                        const __m512 chunk = _mm512_load_ps(
                        mat.data() + ((i * columnCount) + (j * blockCount)));  // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)

                        sum += _mm512_reduce_add_ps(chunk);
                    }
                    else if constexpr (std::is_same_v<coordinate, double>)
                    {
                        const __m512d chunk = _mm512_load_pd(
                        mat.data() + ((i * columnCount) + (j * blockCount)));  // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)

                        sum += _mm512_reduce_add_pd(chunk);
                    }
                }
            }

            CHECK(sum == rows * cols);
        }
    }


    TEMPLATE_TEST_CASE_SIG("Check using load for aligned memory",
                           "[matrixlarge][constructor][diagonal]",
                           ((Coordinate coordinate, unsigned int rows, unsigned int cols), coordinate, rows, cols),
                           (int32_t, 3, 4),
                           (int32_t, 3, 16),
                           (int32_t, 3, 25),
                           (int64_t, 8, 5),
                           (int64_t, 8, 8),
                           (int64_t, 13, 19),
                           (float, 1, 4),
                           (float, 5, 16),
                           (float, 6, 35),
                           (double, 2, 7),
                           (double, 4, 8),
                           (double, 5, 17))
    {
        constexpr coordinate                          testDiagValue{ 3 };
        constexpr MatrixLarge<coordinate, rows, cols> mat(testDiagValue);

        SECTION("Check that each diagonal element equals testDiagValue")
        {
            // Go along the smallest dimension
            const auto diagSize = rows < cols ? rows : cols;

            for (size_t i{}; i < diagSize; ++i)
            {
                CHECK(mat(i, i) == testDiagValue);
            }
        }

        SECTION("Check that all other elements are null")
        {
            for (size_t i{}; i < rows; ++i)
            {
                for (size_t j{}; j < cols; ++j)
                {
                    if (i != j)
                    {
                        CHECK(mat(i, j) == static_cast<coordinate>(0));
                    }
                }
            }
        }
    }


    TEMPLATE_TEST_CASE_SIG("Operator ==",
                           "[matrixlarge][operator][comparision]",
                           ((Coordinate coordinate, unsigned int rows, unsigned int cols), coordinate, rows, cols),
                           (int32_t, 123, 244),
                           (int32_t, 21, 117),
                           (int64_t, 32, 101),
                           (int64_t, 51, 89),
                           (float, 1, 4),
                           (float, 5, 16),
                           (float, 6, 35),
                           (double, 2, 7),
                           (double, 4, 8),
                           (double, 5, 17))
    {
        const auto mat = generate_random_matrix<coordinate, rows, cols>(0, 1'000'000);

        SECTION("Check equal matrices")
        {
            const auto copy = mat;

            CHECK(mat == copy);
        }

        SECTION("Check distinct matrices")
        {
            auto distinctCopy            = mat;
            const auto [rowIdx, colIdx]  = generate_random_indices(rows, cols);
            distinctCopy(rowIdx, colIdx) = distinctCopy(rowIdx, colIdx) + 1;

            CHECK(mat != distinctCopy);
        }
    }
}
