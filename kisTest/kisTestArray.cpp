#include "UnitCpp/UnitCpp.h"
#include <kisCore/kisArray.h>
#include <kisCore/kisFixedArray.h>
#include <kisCore/kisFile.h>

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
TEST(Array, AddAndResize)
{
    kisArray<uint32_t> array;
    TEST_EQUAL(array.num(), 0u);

    array.add(1);
    array.add() = 2;
    TEST_EQUAL(array.num(), 2u);

    // Grows with zeroes, keeps what was there.
    array.resize(5);
    TEST_EQUAL(array.num(), 5u);
    TEST_EQUAL(array[1], 2u);
    TEST_EQUAL(array[4], 0u);

    array.resize(1);
    TEST_EQUAL(array.num(), 1u);
    TEST_EQUAL(array[0], 1u);

    const uint32_t more[3] = { 7, 8, 9 };
    array.add(more, 3);
    TEST_EQUAL(array.num(), 4u);
    TEST_EQUAL(array[3], 9u);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
TEST(Array, Reserve)
{
    kisArray<uint8_t> array;
    array.reserve(100);
    TEST_EQUAL(array.num(), 0u);
    TEST_TRUE(array.capacity() >= 100u);

    // Filling the reserved room does not reallocate.
    const uint8_t* data = array.dataPointer();
    array.resize(100);
    TEST_TRUE(array.dataPointer() == data);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
TEST(Array, AddConstructsElement)
{
    kisArray<kisFilePathString> array;
    kisFilePathString& path = array.add();
    TEST_EQUAL(path.len(), 0u);
    path.concat("editor/plane.kmesh");
    TEST_TRUE(array[0] == "editor/plane.kmesh");
}

//--------------------------------------------------------------------------
// A const fixed array reads by index and by iteration.
//--------------------------------------------------------------------------
TEST(Array, FixedArrayConstAccess)
{
    kisFixedArray<uint32_t, 4> array;
    array.add(3);
    array.add(5);

    const kisFixedArray<uint32_t, 4>& constArray = array;
    TEST_EQUAL(constArray[1], 5u);
    uint32_t sum = 0;
    for(uint32_t value : constArray)
    {
        sum += value;
    }
    TEST_EQUAL(sum, 8u);
}
