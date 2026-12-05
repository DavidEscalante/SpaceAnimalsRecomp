// macOS : cadence du générique de fin (voir cadence_fin.cpp).
#pragma once
#include <cstdint>
namespace hos {
void cadence_fin_register(uint64_t base);   // avant rt_dispatch_finalize
}
