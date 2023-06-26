#include <cinttypes>
#include <unordered_map>
#include <cassert>

#ifdef MTIME
#include <iostream>
#include "../../bundled/biolib/include/logtools.hpp"
#endif

const std::size_t nelems = 200 * 1000 * 1000;

typedef std::unordered_map<uint64_t, uint8_t> table_t;

void build_hash_table(table_t& table);
void query_table(table_t const& table);
void remove_elements_from_table(table_t& table);

int main()
{
    table_t table;
#ifdef MTIME
    std::size_t elapsed;
    logging_tools::micro_timer timer(10);
    timer.start();
#endif
    build_hash_table(table);
#ifdef MTIME
    elapsed = timer.stop();
    std::cerr << "Building took = " << elapsed << "us\n";
    timer.start();
#endif
    query_table(table);
#ifdef MTIME
    elapsed = timer.stop();
    std::cerr << "Querying took = " << elapsed << "us\n";
    timer.start();
#endif
    remove_elements_from_table(table);
#ifdef MTIME
    elapsed = timer.stop();
    std::cerr << "Deleting took = " << elapsed << "us\n";
#endif

    return 0;
}

void build_hash_table(table_t& table)
{
    table.reserve(nelems);
    for (std::size_t i = 0; i < nelems; ++i) {
        table.emplace(i, static_cast<uint8_t>(0));
    }
}

void query_table(table_t const& table)
{
    volatile uint8_t result;
    for (std::size_t i = 0; i < nelems; ++i) {
        result = table.at(i);
    }
    result = result;
}

void remove_elements_from_table(table_t& table)
{
    for (std::size_t i = 0; i < nelems; ++i) {
        table.extract(i);
    }
    assert(table.size() == 0);
}