#include "fast/TextureBudget.h"
#include <cassert>

int main() {
    constexpr uint64_t MiB = 1024 * 1024;
    constexpr uint64_t GiB = 1024 * MiB;
    assert(Fast::TextureBudgetBytes(0) == 128 * MiB);
    assert(Fast::TextureBudgetBytes(16 * GiB, -1) == UINT64_MAX);
    assert(Fast::TextureBudgetBytes(4 * GiB) == 128 * MiB);
    assert(Fast::TextureBudgetBytes(8 * GiB) == 256 * MiB);
    assert(Fast::TextureBudgetBytes(16 * GiB) == 512 * MiB);
    assert(Fast::TextureBudgetBytes(32 * GiB) == 512 * MiB);
    assert(Fast::TextureBudgetBytes(16 * GiB, 128) == 128 * MiB);
    assert(Fast::TextureBudgetBytes(16 * GiB, 1) == 64 * MiB);
    assert(Fast::TextureBudgetBytes(16 * GiB, 4096) == 512 * MiB);
#ifdef TWO_SHIP_TV_BUDGET_TEST
    // Same inputs as the tvOS renderer: current footprint and remaining process headroom, not installed RAM.
    static_assert(Fast::TVOSAdaptiveBudget(900*MiB,1198*MiB,true,false) == 224*MiB);
    static_assert(Fast::TVOSAdaptiveBudget(1024*MiB,2352*MiB,true,false) == 543*MiB);
    static_assert(Fast::TVOSAdaptiveBudget(1024*MiB,5*GiB,true,false) == 768*MiB);
    static_assert(Fast::TVOSAdaptiveBudget(2000*MiB,32*MiB,true,false) == 32*MiB);
    static_assert(Fast::TVOSAdaptiveBudget(800*MiB,3*GiB,true,true) == 32*MiB);
    static_assert(Fast::TVOSAdaptiveBudget(0,0,false,false) == 128*MiB);
#endif
    assert(Fast::TVOSTextureBudgetBytes(0) == 32 * MiB);
    assert(Fast::TVOSTextureBudgetBytes(256 * MiB) == 64 * MiB);
    assert(Fast::TVOSTextureBudgetBytes(2 * GiB) == 128 * MiB);
    assert(Fast::TextureStorageBytes(1024, 1024) == 4 * MiB);
    assert(Fast::TextureStorageBytes(8192, 8192) == 256 * MiB);
    assert(!Fast::TextureCanBeEvicted(10, 10, false));
    assert(!Fast::TextureCanBeEvicted(9, 10, true));
    assert(!Fast::TextureCanBeEvicted(9, 10, false));
    assert(!Fast::TextureCanBeEvicted(9, 68, false));
    assert(Fast::TextureCanBeEvicted(9, 69, false));
    assert(!Fast::TextureCanBeEvicted(9, 69, true));
}
