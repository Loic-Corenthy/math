#pragma once

#include "algebra/Internal.hpp"

#include <array>
#include <cstdint>
#include <stdexcept>

#ifdef AVX_ENABLED_ON_CPU
#include <immintrin.h>
#endif

namespace LCNS::large
{

    template <Coordinate coordinate, unsigned int rows, unsigned int cols>
    class MatrixLarge
    {
    public:
        /*!
         * @brief Default constructor.
         */
        constexpr MatrixLarge() = default;

        /*!
         * @brief Constructor with scalar parameter.
         * @param scalar is the scalar value that will be set to the diagonal coefficients
         */
        constexpr explicit MatrixLarge(auto scalar);

        /*!
         * @brief Accessor (read/write)
         * @param i is the index of the row where to find the coefficient to access
         * @param j is the index of the column where to find the coefficient to access
         * @return a reference on the corresponding coefficient
         */
        [[nodiscard]] constexpr coordinate& operator()(unsigned int i, unsigned int j);

        /*!
         * @brief Accessor (read only)
         * @param i is the index of the row where to find the coefficient to access
         * @param j is the index of the column where to find the coefficient to access
         * @return the corresponding coefficient
         */
        [[nodiscard]] constexpr coordinate operator()(unsigned int i, unsigned int j) const;

        /*!
         * @brief Comparision operator
         * @param rhs is the matrix to compare coefficients from
         * @return true if all coordinates of this matrix and rhs are equal
         */
        constexpr bool operator==(const MatrixLarge<coordinate, rows, cols>& rhs) const;

        /*!
         * @brief Addition operator. Do not modify this object.
         * @param rhs is the matrix to add to this one
         * @return a matrix corresponding to the addition: this + rhs
         */
        constexpr MatrixLarge<coordinate, rows, cols> operator+(const MatrixLarge<coordinate, rows, cols>& rhs) const;

        /*!
         * @brief Substraction operator. Do not modify this object.
         * @param rhs is the matrix whose coeffients will be substracted from this one
         * @return a matrix corresponding to the substraction: this - rhs
         */
        constexpr MatrixLarge<coordinate, rows, cols> operator-(const MatrixLarge<coordinate, rows, cols>& rhs) const;

        /*!
         * @brief Multiplication by a scalar operator
         * @param scalar is the scalar value that will multiply all the coefficients
         * @return a reference on this object after the operation
         */
        MatrixLarge<coordinate, rows, cols>& operator*=(auto scalar);

        /*!
         * @brief Division by a scalar operator
         * @param scalar is the scalar value from which all the coefficients will be divided
         * @return a reference on this object after the operation
         */
        MatrixLarge<coordinate, rows, cols>& operator/=(auto scalar);

        /*!
         * @brief Get the matrix dimentions
         * @return a tuple with the row and column counts. To be used as `const auto [rows, cols] = matrix.dimensions();`
         */
        [[nodiscard]] constexpr std::tuple<unsigned int, unsigned int> dimensions() const;

        /*!
         * @brief Get a pointer to the internal coefficients (read/write)
         * @return a pointer to the first element of _coeff
         */
        [[nodiscard]] coordinate* data();

        /*!
         * @brief Get a pointer to the internal coefficients (read only)
         * @return a pointer to the first element of _coeff
         */
        [[nodiscard]] const coordinate* data() const;

    private:
        /*!
         * @brief Unnamed helper function to get the 1D equalent of i and j
         * @param i is the index of the row where to find the coefficient to access
         * @param j is the index of the column where to find the coefficient to access
         * @return the equivalent index to access the coefficient in _coeff
         */
        constexpr unsigned int to1D(unsigned int i, unsigned int j) const;

    private:
#if defined(AVX512_ENABLED)
        static constexpr unsigned int _blockSize{ 64 };
#elif defined(AVX2_ENBALED)
        static constexpr unsigned int _blockSize{ 32 };
#endif

        static consteval unsigned int _numElementsPerBlock()
        {
            // Fix me
            return static_cast<unsigned int>(_blockSize / sizeof(coordinate));
        }

        static consteval unsigned int _numBlocksPerRow()
        {
            // Remember that cols determine the number of elements in a row!!
            // constexpr auto res = std::div(static_cast<int>(cols), numElements);
            constexpr auto res = cols / _numElementsPerBlock();
            constexpr auto mod = cols % _numElementsPerBlock();

            return mod == 0 ? res : res + 1;
        }

        /*!
         * @brief Compute the num of elements in each row of the matrix including padding
         * @return The next number following cols that is a multiple of the aligned memory size
         */
        static consteval unsigned int _numPaddedCols()
        {
            // Fix me
            return _numElementsPerBlock() * _numBlocksPerRow();
        }

        unsigned int _rows = rows;
        unsigned int _cols = cols;

#if defined(AVX_ENABLED_ON_CPU)
        alignas(_blockSize) std::array<coordinate, _numPaddedCols() * rows> _coeff{};
#else
        std::array<coordinate, _numPaddedCols() * rows> _coeff{};
#endif

        // Grant friendship to a dedicated test peer class
        friend struct MatrixLargeTestAccess;
    };

    template <Coordinate coordinate, unsigned int rows, unsigned int cols>
    constexpr MatrixLarge<coordinate, rows, cols>::MatrixLarge(auto scalar)
    {
        static_assert(std::is_same_v<decltype(scalar), coordinate>);

        const auto diag = std::min(_rows, _cols);

        for (unsigned int i = 0; i < diag; ++i)
        {
            for (unsigned int j = 0; j < diag; ++j)
            {
                _coeff[to1D(i, j)] = (i == j) ? scalar : static_cast<coordinate>(0);
            }
        }
    }

    template <Coordinate coordinate, unsigned int rows, unsigned int cols>
    constexpr unsigned int MatrixLarge<coordinate, rows, cols>::to1D(unsigned int i, unsigned int j) const
    {
        auto result = (i * _numPaddedCols()) + j;
        return result;
    }

    template <Coordinate coordinate, unsigned int rows, unsigned int cols>
    constexpr coordinate& MatrixLarge<coordinate, rows, cols>::operator()(unsigned int i, unsigned int j)
    {
        if (rows <= i || cols <= j)
        {
            throw std::out_of_range("Index out of range to access matrix coefficient");
        }

        return _coeff[to1D(i, j)];
    }

    template <Coordinate coordinate, unsigned int rows, unsigned int cols>
    constexpr coordinate MatrixLarge<coordinate, rows, cols>::operator()(unsigned int i, unsigned int j) const
    {
        if (rows <= i || cols <= j)
        {
            throw std::out_of_range("Index out of range to access matrix coefficient");
        }

        return _coeff[to1D(i, j)];
    }

    template <Coordinate coordinate, unsigned int rows, unsigned int cols>
    constexpr bool MatrixLarge<coordinate, rows, cols>::operator==(const MatrixLarge<coordinate, rows, cols>& rhs) const
    {
        // If the dimensions differ, the matrices are not equal
        if (_rows != rhs._rows || _cols != rhs._cols)
        {
            return false;
        }

        bool areEqual{ true };

        for (unsigned int i{}; i < _coeff.size(); i += _numElementsPerBlock())
        {
            if constexpr (std::is_same_v<coordinate, int32_t> or std::is_same_v<coordinate, uint32_t>)
            {
                const __m512i   lhsBlock = _mm512_load_epi32(_coeff.data() + i);
                const __m512i   rhsBlock = _mm512_load_epi32(rhs._coeff.data() + i);
                const __mmask16 mask     = _mm512_cmpeq_epi32_mask(lhsBlock, rhsBlock);
                areEqual &= mask == 0XFFFF;  // 16 elements in mask
            }
            else if constexpr (std::is_same_v<coordinate, int64_t> or std::is_same_v<coordinate, uint64_t>)
            {
                const __m512i  lhsBlock = _mm512_load_epi64(_coeff.data() + i);
                const __m512i  rhsBlock = _mm512_load_epi64(rhs._coeff.data() + i);
                const __mmask8 mask     = _mm512_cmpeq_epi64_mask(lhsBlock, rhsBlock);
                areEqual &= mask == 0XFF;  // 8 elements in mask
            }
            else if constexpr (std::is_same_v<coordinate, float>)
            {
                const __m512    lhsBlock = _mm512_load_ps(_coeff.data() + i);
                const __m512    rhsBlock = _mm512_load_ps(rhs._coeff.data() + i);
                const __mmask16 mask     = _mm512_cmpeq_ps_mask(lhsBlock, rhsBlock);
                areEqual &= mask == 0XFFFF;  // 16 elements in mask
            }
            else if constexpr (std::is_same_v<coordinate, double>)
            {
                const __m512d  lhsBlock = _mm512_load_pd(_coeff.data() + i);
                const __m512d  rhsBlock = _mm512_load_pd(rhs._coeff.data() + i);
                const __mmask8 mask     = _mm512_cmpeq_pd_mask(lhsBlock, rhsBlock);
                areEqual &= mask == 0XFF;  // 8 elements in mask
            }
            else
            {
                static_assert(false, "Unsupported type for coordinate");
            }
        }

        return areEqual;
    }

    template <Coordinate coordinate, unsigned int rows, unsigned int cols>
    constexpr MatrixLarge<coordinate, rows, cols> MatrixLarge<coordinate, rows, cols>::operator+(const MatrixLarge<coordinate, rows, cols>& rhs) const
    {
        MatrixLarge<coordinate, rows, cols> result;

        // If the dimensions differ, we can't add them
        if (_rows != rhs._rows || _cols != rhs._cols)
        {
            return result;
        }

        for (unsigned int i{}; i < _coeff.size(); i += _numElementsPerBlock())
        {
            if constexpr (std::is_same_v<coordinate, int32_t> or std::is_same_v<coordinate, uint32_t>)
            {
                const __m512i lhsBlock = _mm512_load_epi32(_coeff.data() + i);
                const __m512i rhsBlock = _mm512_load_epi32(rhs._coeff.data() + i);
                // const __mmask16 mask     =
            }
            else if constexpr (std::is_same_v<coordinate, int64_t> or std::is_same_v<coordinate, uint64_t>)
            {
                const __m512i  lhsBlock = _mm512_load_epi64(_coeff.data() + i);
                const __m512i  rhsBlock = _mm512_load_epi64(rhs._coeff.data() + i);
                const __mmask8 mask     = _mm512_cmpeq_epi64_mask(lhsBlock, rhsBlock);
            }
            else if constexpr (std::is_same_v<coordinate, float>)
            {
                const __m512    lhsBlock = _mm512_load_ps(_coeff.data() + i);
                const __m512    rhsBlock = _mm512_load_ps(rhs._coeff.data() + i);
                const __mmask16 mask     = _mm512_cmpeq_ps_mask(lhsBlock, rhsBlock);
            }
            else if constexpr (std::is_same_v<coordinate, double>)
            {
                const __m512d  lhsBlock = _mm512_load_pd(_coeff.data() + i);
                const __m512d  rhsBlock = _mm512_load_pd(rhs._coeff.data() + i);
                const __mmask8 mask     = _mm512_cmpeq_pd_mask(lhsBlock, rhsBlock);
            }
            else
            {
                static_assert(false, "Unsupported type for coordinate");
            }
        }

        return result;
    }

    template <Coordinate coordinate, unsigned int rows, unsigned int cols>
    constexpr std::tuple<unsigned int, unsigned int> MatrixLarge<coordinate, rows, cols>::dimensions() const
    { return std::make_tuple(_rows, _cols); }

    template <Coordinate coordinate, unsigned int rows, unsigned int cols>
    coordinate* MatrixLarge<coordinate, rows, cols>::data()
    { return _coeff.data(); }

    template <Coordinate coordinate, unsigned int rows, unsigned int cols>
    const coordinate* MatrixLarge<coordinate, rows, cols>::data() const
    { return _coeff.data(); }
}
