// GENESIS unit tests: vector arithmetic and tolerance helpers.
//
// Expected values are analytic and are stated in the comments of each
// case. Tolerances follow GENESIS section 7.4: exact dyadic inputs are
// compared with a tight tolerance that only guards accumulation nuance.

#include "test_framework.hpp"

#include "genesis/math/tolerance.hpp"
#include "genesis/math/vec3.hpp"

#include <cmath>
#include <limits>

using genesis::math::Vec3;

namespace {

// Dyadic exact values: 0.5, 2.0, 4.0, 0.25, 0.125, 0.0625.
constexpr double TIGHT_ATOL = 1e-15;
constexpr double TIGHT_RTOL = 1e-15;

GENESIS_TEST(math, addition_and_subtraction) {
    const Vec3 a{1.0, 2.0, 3.0};
    const Vec3 b{0.5, -0.25, 0.125};
    const Vec3 sum = a + b;
    GENESIS_CHECK_NEAR(sum.x, 1.5, TIGHT_ATOL, TIGHT_RTOL);
    GENESIS_CHECK_NEAR(sum.y, 1.75, TIGHT_ATOL, TIGHT_RTOL);
    GENESIS_CHECK_NEAR(sum.z, 3.125, TIGHT_ATOL, TIGHT_RTOL);
    const Vec3 difference = sum - b;
    GENESIS_CHECK_NEAR(difference.x, a.x, TIGHT_ATOL, TIGHT_RTOL);
    GENESIS_CHECK_NEAR(difference.y, a.y, TIGHT_ATOL, TIGHT_RTOL);
    GENESIS_CHECK_NEAR(difference.z, a.z, TIGHT_ATOL, TIGHT_RTOL);
}

GENESIS_TEST(math, scalar_product_and_quotient) {
    const Vec3 a{2.0, -4.0, 0.5};
    const Vec3 scaled = a * 0.5;
    GENESIS_CHECK_NEAR(scaled.x, 1.0, TIGHT_ATOL, TIGHT_RTOL);
    GENESIS_CHECK_NEAR(scaled.y, -2.0, TIGHT_ATOL, TIGHT_RTOL);
    GENESIS_CHECK_NEAR(scaled.z, 0.25, TIGHT_ATOL, TIGHT_RTOL);
    const Vec3 reversed = 0.25 * a;
    GENESIS_CHECK_NEAR(reversed.x, 0.5, TIGHT_ATOL, TIGHT_RTOL);
    const Vec3 divided = a / 2.0;
    GENESIS_CHECK_NEAR(divided.y, -2.0, TIGHT_ATOL, TIGHT_RTOL);
    const Vec3 negated = -a;
    GENESIS_CHECK_NEAR(negated.x, -2.0, TIGHT_ATOL, TIGHT_RTOL);
}

GENESIS_TEST(math, dot_product) {
    // (1,2,3) . (4,-5,6) = 4 - 10 + 18 = 12.
    const Vec3 a{1.0, 2.0, 3.0};
    const Vec3 b{4.0, -5.0, 6.0};
    GENESIS_CHECK_NEAR(genesis::math::dot(a, b), 12.0, TIGHT_ATOL, TIGHT_RTOL);
    GENESIS_CHECK_NEAR(genesis::math::dot(a, a), 14.0, TIGHT_ATOL, TIGHT_RTOL);
    GENESIS_CHECK_NEAR(genesis::math::dot(a, -a), -14.0, TIGHT_ATOL, TIGHT_RTOL);
}

GENESIS_TEST(math, cross_product) {
    // e_x x e_y = e_z; e_y x e_x = -e_z; e_x x e_x = 0.
    const Vec3 e_x{1.0, 0.0, 0.0};
    const Vec3 e_y{0.0, 1.0, 0.0};
    const Vec3 e_z = genesis::math::cross(e_x, e_y);
    GENESIS_CHECK_NEAR(e_z.z, 1.0, TIGHT_ATOL, TIGHT_RTOL);
    GENESIS_CHECK_NEAR(e_z.x, 0.0, TIGHT_ATOL, TIGHT_RTOL);
    GENESIS_CHECK_NEAR(e_z.y, 0.0, TIGHT_ATOL, TIGHT_RTOL);
    const Vec3 minus_e_z = genesis::math::cross(e_y, e_x);
    GENESIS_CHECK_NEAR(minus_e_z.z, -1.0, TIGHT_ATOL, TIGHT_RTOL);
    const Vec3 zero = genesis::math::cross(e_x, e_x);
    GENESIS_CHECK_NEAR(zero.x + zero.y + zero.z, 0.0, TIGHT_ATOL, TIGHT_RTOL);
    // (1,2,3) x (4,5,6) = (-3, 6, -3).
    const Vec3 a{1.0, 2.0, 3.0};
    const Vec3 b{4.0, 5.0, 6.0};
    const Vec3 product = genesis::math::cross(a, b);
    GENESIS_CHECK_NEAR(product.x, -3.0, TIGHT_ATOL, TIGHT_RTOL);
    GENESIS_CHECK_NEAR(product.y, 6.0, TIGHT_ATOL, TIGHT_RTOL);
    GENESIS_CHECK_NEAR(product.z, -3.0, TIGHT_ATOL, TIGHT_RTOL);
}

GENESIS_TEST(math, norms) {
    // |(3,4,0)| = 5, squared norm 25.
    const Vec3 a{3.0, 4.0, 0.0};
    GENESIS_CHECK_NEAR(genesis::math::squared_norm(a), 25.0, TIGHT_ATOL, TIGHT_RTOL);
    GENESIS_CHECK_NEAR(genesis::math::norm(a), 5.0, TIGHT_ATOL, TIGHT_RTOL);
    const Vec3 zero{};
    GENESIS_CHECK_NEAR(genesis::math::norm(zero), 0.0, TIGHT_ATOL, TIGHT_RTOL);
}

GENESIS_TEST(math, finite_checks) {
    // The largest exponent of the finiteness case: one step below the
    // overflow range of the double format.
    constexpr double LARGE_FINITE = 1e300;
    GENESIS_CHECK(genesis::math::is_finite(Vec3{0.0, -1.0, LARGE_FINITE}));
    GENESIS_CHECK(
        !genesis::math::is_finite(Vec3{std::numeric_limits<double>::infinity(), 0.0, 0.0}));
    GENESIS_CHECK(
        !genesis::math::is_finite(Vec3{0.0, std::numeric_limits<double>::quiet_NaN(), 0.0}));
}

GENESIS_TEST(math, equality_and_nearly_equal) {
    const Vec3 reference{1.0, 2.0, 3.0};
    const Vec3 same{1.0, 2.0, 3.0};
    const Vec3 different{1.0, 2.0, 4.0};
    GENESIS_CHECK(reference == same);
    GENESIS_CHECK(!(reference == different));
    // 1 + 2^-52 is the next representable double above 1.
    const double next = 1.0 + std::numeric_limits<double>::epsilon();
    const genesis::math::Tolerance loose{1e-12, 1e-12};
    const genesis::math::Tolerance strict{1e-18, 0.0};
    GENESIS_CHECK(genesis::math::nearly_equal(next, 1.0, loose));
    GENESIS_CHECK(!genesis::math::nearly_equal(next, 1.0, strict));
    GENESIS_CHECK(genesis::math::nearly_equal(Vec3{next, 0.0, 0.0}, Vec3{1.0, 0.0, 0.0}, loose));
}

GENESIS_TEST(math, relative_error) {
    GENESIS_CHECK_NEAR(genesis::math::relative_error(1.0, 1.0), 0.0, 1e-18, 0.0);
    // relative_error(1.1, 1.0) = 0.1.
    GENESIS_CHECK_NEAR(genesis::math::relative_error(1.1, 1.0), 0.1, 1e-15, 1e-12);
    GENESIS_CHECK(std::isinf(genesis::math::relative_error(1.0, 0.0)));
    GENESIS_CHECK_NEAR(genesis::math::relative_error(0.0, 0.0), 0.0, 1e-18, 0.0);
}

} // namespace

GENESIS_TEST_MAIN()
