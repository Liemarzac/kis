#include "UnitCpp/UnitCpp.h"
#include <kisCore/kisFixedHashMap.h>

uint32_t hashFuncQuarter(uint32_t c)
{
    return c / 4;
}

TEST(FixedHashMap, Simple)
{
    kisFixedHashMap<uint32_t, uint32_t, 100, hashFuncQuarter> map;

    // Fill the map.
    for(uint32_t i = 0; i < 100; ++i)
    {
        auto itr = map.add(i);
        uint32_t& value = itr.getValue();
        value = i *10;
    }

    bool keysFound[100];
    memset(keysFound, 0, sizeof(keysFound));

    // Test is the key and values are correct.
    for(auto itr = map.begin(); itr.isValid(); ++itr)
    {
        uint32_t key = itr.getKey();
        uint32_t value = itr.getValue();

        KIS_ASSERT(key < 100);

        TEST_EQUAL(value, key * 10);
        TEST_FALSE(keysFound[key]);
    
        keysFound[key] = true;
    }

    // Test if we have found all keys during the iteration.
    for(int i = 0; i < 100; i++)
    {
        TEST_TRUE(keysFound[i]);
    }
}


//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
TEST(FixedHashMap, FindMissingKey)
{
    kisFixedHashMap<uint32_t, uint32_t, 16, hashFuncQuarter> map;
    TEST_FALSE(map.find(3).isValid());

    map.add(3).getValue() = 30;
    map.add(7).getValue() = 70;     // Same bucket as 3.

    auto found = map.find(7);
    TEST_TRUE(found.isValid());
    TEST_TRUE(found.isValid() && found.getValue() == 70);

    TEST_FALSE(map.find(4).isValid());      // Same bucket, not in the map.
    TEST_FALSE(map.find(100).isValid());    // Empty bucket.

    map.remove(3);
    TEST_FALSE(map.find(3).isValid());
    TEST_TRUE(map.find(7).isValid());
}
