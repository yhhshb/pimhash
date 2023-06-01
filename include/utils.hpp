#ifndef UTILS_HPP
#define UTILS_HPP

namespace pimhash {

template <typename T>
class counting_iterator
{
    public:
        counting_iterator(T val) : mval(val) {}
        T operator*() const noexcept {return mval;}
        counting_iterator const& operator++() {++mval; return *this;}
        counting_iterator operator++(int) {auto current = *this; ++mval; return current;}

    private:
        T mval;
        friend bool operator==(counting_iterator const& a, counting_iterator const& b) {return a.mval == b.mval;}
        friend bool operator!=(counting_iterator const& a, counting_iterator const& b) {return not (a == b);}
};

} // namespace pimhash

#endif // UTILS_HPP