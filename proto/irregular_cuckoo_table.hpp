#pragma once
#include <vector>
#include <cassert>
#include <queue>
#include <Function.h>
#include <MurmurHash64.h>
#include <iostream>

namespace sichash {
struct HashedKey {
    uint64_t mhc;

    HashedKey() {
        this->mhc = 0;
    }

    explicit HashedKey(uint64_t mhc) {
        this->mhc = mhc;
    }

    explicit HashedKey(const std::string &element, uint32_t seed = 0) {
        uint64_t stringHash = util::MurmurHash64(element.data(), element.length());
        uint64_t modified = stringHash + seed;
        mhc = util::MurmurHash64(&modified, sizeof(uint64_t));
    }

    [[nodiscard]] inline uint64_t hash(int hashFunctionIndex, size_t range) const {
        return util::fastrange64(util::remix(mhc + hashFunctionIndex), range);
    }
};

struct IrregularCuckooHashTableConfig {
    uint64_t threshold1 = UINT64_MAX / 100 * 50; // 50%
    uint64_t threshold2 = UINT64_MAX / 100 * 20; // 25%
    size_t maxEntries = 0;
};

#define RATTLE_KICKING

class IrregularCuckooHashTable {
    public:
        struct TableEntry {
            HashedKey hash;
            uint16_t hashFunctionIndex = 0;
            uint8_t hashFunctionMask = 0;

            inline size_t currentCell(size_t currSeed, size_t currM) {
                return hash.hash((hashFunctionIndex & hashFunctionMask) + currSeed, currM);
            }
        };

        TableEntry *heap;
        std::vector<TableEntry*> cells;
        size_t M = 0;

        explicit IrregularCuckooHashTable(IrregularCuckooHashTableConfig config_)
                : config(config_) {
            heap = new TableEntry[config.maxEntries];
        }

        ~IrregularCuckooHashTable() {
            delete[] heap;
        }

        static std::string name() {
            return "IrregularCuckooHashTable";
        }

        void prepare(HashedKey hash) {
            assert(numEntries < config.maxEntries);
            heap[numEntries].hash = hash;
            if (hash.mhc <= config.threshold1) {
                heap[numEntries].hashFunctionMask = 0b001;
            } else if (hash.mhc <= config.threshold2) {
                heap[numEntries].hashFunctionMask = 0b011;
            } else {
                heap[numEntries].hashFunctionMask = 0b111;
            }
            numEntries++;
        }

        bool construct(size_t M_, size_t seed_) {
            M = M_;
            seed = seed_;
            cells.clear();
            cells.resize(M, nullptr);
            for (size_t i = 0; i < numEntries; i++) {
                if (!insert(&heap[i])) {
                    return false;
                }
            }
            return true;
        }

    private:
        size_t numEntries = 0;
        size_t seed = 0;
        const IrregularCuckooHashTableConfig config;

        bool insert(TableEntry *entry) {
            size_t tries = 0;
            while (tries < 10000) {
                size_t cell = entry->currentCell(seed, M);
                #ifdef RATTLE_KICKING
                    if (cells[cell] == nullptr || entry->hashFunctionIndex >= cells[cell]->hashFunctionIndex) {
                        std::swap(entry, cells[cell]);
                    }
                #else
                    std::swap(entry, cells[cell]);
                #endif

                if (entry == nullptr) {
                    return true;
                }
                entry->hashFunctionIndex++;
                tries++;
            }
            return false;
        }
};
} // Namespace sichash