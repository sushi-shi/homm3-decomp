#ifndef HOMM3_TESTS_SAME_TYPE_H
#define HOMM3_TESTS_SAME_TYPE_H

// The VC6 SDK predates <type_traits>.
template <class A, class B> constexpr bool sameType = false;
template <class T> constexpr bool sameType<T, T> = true;

#endif
