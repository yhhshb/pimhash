extern "C" {
#include "khash.h"
}
#include <inttypes.h>
#include <stdexcept>

#ifdef MTIME
#include <iostream>
#include "stdio.h"
#include "../../bundled/biolib/include/logtools.hpp"
#endif


KHASH_MAP_INIT_INT64(64, unsigned char)

const std::size_t nelems = 200 * 1000 * 1000;

typedef khash_t(64) table_t;

void build_hash_table(table_t* table);
void query_table(table_t const * const table);
void remove_elements_from_table(table_t* table);

int main ()
{
#ifdef MTIME
    std::size_t elapsed;
    logging_tools::micro_timer timer(10);
#endif
	table_t *table = kh_init(64);
#ifdef MTIME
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
    kh_destroy(64, table);
    return 0;
}

void build_hash_table(table_t* table)
{
    khiter_t itr;
    int ret;
    kh_resize(64, table, nelems);
    for (uint64_t i = 0; i < nelems; ++i) {
        itr = kh_put(64, table, i, &ret);
        if (ret != 1) throw std::runtime_error("Brand new insertion failed");
        kh_value(table, itr) = static_cast<uint8_t>(i);
    }
}

void query_table(table_t const * const table)
{
    khiter_t itr;
    for (uint64_t i = 0; i < nelems; ++i) {
        itr = kh_get(64, table, i);
        volatile uint8_t val = kh_value(table, itr);
        if (val != static_cast<uint8_t>(i)) throw std::runtime_error("Unable to retrieve exact value");
    }
}

void remove_elements_from_table(table_t* table)
{
    khiter_t itr;
    for (uint64_t i = 0; i < nelems; ++i) {
        itr = kh_get(64, table, i);
        kh_del(64, table, itr);
    }
}