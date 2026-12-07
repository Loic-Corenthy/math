#include "large/MatrixLarge.hpp"

#include "Helper.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_template_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#ifdef AVX_ENABLED_ON_CPU
#include <immintrin.h>
#endif

#include <print>

namespace LCNS::large
{
    struct MatrixLargeTestAccess
    {
        template <Coordinate coordinate, unsigned int rows, unsigned int cols>
        static auto& coeffs(MatrixLarge<coordinate, rows, cols>& mat)
        {
            // Just return the array of coefficients
            return mat._coeff;
        }

        template <Coordinate coordinate, unsigned int rows, unsigned int cols>
        static unsigned int paddedCols(const MatrixLarge<coordinate, rows, cols>& mat)
        { return mat._numPaddedCols(); }

        template <Coordinate coordinate, unsigned int rows, unsigned int cols>
        static unsigned int numElementsPerBlock(const MatrixLarge<coordinate, rows, cols>& mat)
        { return mat._numElementsPerBlock(); }

        template <Coordinate coordinate, unsigned int rows, unsigned int cols>
        static unsigned int numBlockPerRow(const MatrixLarge<coordinate, rows, cols>& mat)
        { return mat._numBlocksPerRow(); }
    };

    using Access = MatrixLargeTestAccess;

    void matPrint(const auto& mat)
    {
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

    template <Coordinate coordinate, unsigned int rows, unsigned int cols>
    void matPrintInternal(MatrixLarge<coordinate, rows, cols>& mat)
    {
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

    TEMPLATE_TEST_CASE_SIG("Check internal matrix size",
                           "[template][fixture][product]",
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
                           "[template][fixture][product]",
                           ((Coordinate coordinate, unsigned int rows, unsigned int cols), coordinate, rows, cols),
                           (int32_t, 3, 4),
                           (int32_t, 3, 16),
                           (int32_t, 3, 25),
                           (double, 2, 7))
    {
        MatrixLarge<coordinate, rows, cols> mat;

        std::println("BEFORE setting the values in the matrix");
        std::println("Normal matrix view:");
        matPrint(mat);

        std::println("Internal matrix view");
        matPrintInternal(mat);

        for (size_t i{}; i < rows; ++i)
        {
            for (size_t j{}; j < cols; ++j)
            {
                mat(i, j) = static_cast<coordinate>(1);
            }
        }

        std::println("AFTER setting the values in the matrix");
        std::println("Normal matrix view:");
        matPrint(mat);

        std::println("Internal matrix view");
        matPrintInternal(mat);


        SECTION("Check loading aligned memory")
        {
            coordinate sum{};

            for (size_t i{}; i < rows; ++i)
            {
                for (unsigned int j{}; j < Access::numBlockPerRow(mat); ++j)
                {
                    const auto columnCount = Access::paddedCols(mat);
                    const auto blockCount  = Access::numElementsPerBlock(mat);

                    const __m512i chunk = _mm512_load_epi32(
                    mat.data() + ((i * columnCount) + (j * blockCount)));  // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)

                    sum += _mm512_reduce_add_epi32(chunk);
                }
            }

            CHECK(sum == rows * cols);
        }
    }
}
