#ifndef HOMM3_TESTS_SAME_TYPE_H
#define HOMM3_TESTS_SAME_TYPE_H

// The engine branch has the same checks and builds them with the VC6 SDK,
// which has no <type_traits>.
template <class A, class B> constexpr bool sameType = false;
template <class T> constexpr bool sameType<T, T> = true;

#endif
