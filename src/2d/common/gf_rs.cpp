#include "gf_rs.hpp"

#include <algorithm>

namespace barcode::twod {

GfField::GfField(uint32_t primitive, int size, int generator_base)
    : size_(size), generator_base_(generator_base), exp_table_(static_cast<size_t>(size), 0),
      log_table_(static_cast<size_t>(size), 0) {
    uint32_t x = 1;
    for (int i = 0; i < size; ++i) {
        exp_table_[static_cast<size_t>(i)] = static_cast<int>(x);
        x <<= 1;
        if (x >= static_cast<uint32_t>(size)) {
            x ^= primitive;
            x &= static_cast<uint32_t>(size - 1);
        }
    }
    for (int i = 0; i < size - 1; ++i) {
        log_table_[static_cast<size_t>(exp_table_[static_cast<size_t>(i)])] = i;
    }
}

const GfField &GfField::qr_256() {
    static const GfField f(0x011Du, 256, 0);
    return f;
}

const GfField &GfField::datamatrix_256() {
    static const GfField f(0x012Du, 256, 1);
    return f;
}

const GfField &GfField::aztec_16() {
    static const GfField f(0x0013u, 16, 1);
    return f;
}

const GfField &GfField::aztec_64() {
    static const GfField f(0x0043u, 64, 1);
    return f;
}

const GfField &GfField::aztec_256() {
    static const GfField f(0x012Du, 256, 1);
    return f;
}

const GfField &GfField::aztec_1024() {
    static const GfField f(0x0409u, 1024, 1);
    return f;
}

const GfField &GfField::aztec_4096() {
    static const GfField f(0x1069u, 4096, 1);
    return f;
}

namespace {

// Polynomials stored highest-degree first: coeffs[0] * x^(deg) + ... + coeffs.back()
using Poly = std::vector<int>;

void poly_trim(Poly &p) {
    size_t first = 0;
    while (first + 1 < p.size() && p[first] == 0) {
        ++first;
    }
    if (first > 0) {
        p.erase(p.begin(), p.begin() + static_cast<ptrdiff_t>(first));
    }
}

int poly_deg(const Poly &p) {
    if (p.empty() || (p.size() == 1 && p[0] == 0)) {
        return -1;
    }
    return static_cast<int>(p.size()) - 1;
}

int poly_eval_gf2m(const GfField &f, const Poly &p, int x) {
    if (x == 0) {
        return p.empty() ? 0 : p.back();
    }
    int res = 0;
    for (int c : p) {
        res = f.mul(res, x) ^ c;
    }
    return res;
}

Poly poly_add_gf2m(const Poly &a, const Poly &b) {
    const size_t n = std::max(a.size(), b.size());
    Poly r(n, 0);
    for (size_t i = 0; i < a.size(); ++i) {
        r[n - a.size() + i] ^= a[i];
    }
    for (size_t i = 0; i < b.size(); ++i) {
        r[n - b.size() + i] ^= b[i];
    }
    poly_trim(r);
    return r;
}

Poly poly_mul_gf2m(const GfField &f, const Poly &a, const Poly &b) {
    if (poly_deg(a) < 0 || poly_deg(b) < 0) {
        return {0};
    }
    Poly r(a.size() + b.size() - 1u, 0);
    for (size_t i = 0; i < a.size(); ++i) {
        if (a[i] == 0) {
            continue;
        }
        for (size_t j = 0; j < b.size(); ++j) {
            r[i + j] ^= f.mul(a[i], b[j]);
        }
    }
    poly_trim(r);
    return r;
}

Poly poly_scale_gf2m(const GfField &f, const Poly &p, int s) {
    if (s == 0) {
        return {0};
    }
    Poly r(p.size(), 0);
    for (size_t i = 0; i < p.size(); ++i) {
        r[i] = f.mul(p[i], s);
    }
    poly_trim(r);
    return r;
}

bool poly_euclid_gf2m(const GfField &f, Poly r_last, Poly r, int R, Poly &out_sigma,
                      Poly &out_omega) {
    poly_trim(r_last);
    poly_trim(r);
    if (poly_deg(r_last) < poly_deg(r)) {
        std::swap(r_last, r);
    }
    Poly t_last = {0};
    Poly t = {1};

    int guard = 0;
    while (poly_deg(r) >= R / 2) {
        if (++guard > R + 4) {
            return false;
        }
        poly_trim(r_last);
        poly_trim(r);
        if (poly_deg(r) < 0 || r[0] == 0) {
            return false;
        }
        const int r_deg = poly_deg(r);
        const int lead_inv = f.inv(r[0]);
        Poly q = {0};
        while (poly_deg(r_last) >= r_deg && poly_deg(r_last) >= 0) {
            const int prev_deg = poly_deg(r_last);
            const int diff = prev_deg - r_deg;
            const int scale = f.mul(r_last[0], lead_inv);
            Poly term(static_cast<size_t>(diff) + 1u, 0);
            term[0] = scale;
            q = poly_add_gf2m(q, term);
            Poly sub(r.size() + static_cast<size_t>(diff), 0);
            for (size_t i = 0; i < r.size(); ++i) {
                sub[i] = f.mul(r[i], scale);
            }
            r_last = poly_add_gf2m(r_last, sub);
            if (poly_deg(r_last) >= prev_deg) {
                return false;
            }
        }
        const Poly next_t = poly_add_gf2m(poly_mul_gf2m(f, q, t), t_last);
        t_last = std::move(t);
        t = next_t;
        std::swap(r_last, r);
    }

    const int sigma_tilde_0 = t.back();
    if (sigma_tilde_0 == 0) {
        return false;
    }
    const int inv = f.inv(sigma_tilde_0);
    out_sigma = poly_scale_gf2m(f, t, inv);
    out_omega = poly_scale_gf2m(f, r, inv);
    return true;
}

// --- GF(929) helpers for PDF417 ---
constexpr int kMod929 = 929;

int mod929(int x) {
    int r = x % kMod929;
    return r < 0 ? r + kMod929 : r;
}

int add929(int a, int b) { return mod929(a + b); }
int sub929(int a, int b) { return mod929(a - b); }
int mul929(int a, int b) { return mod929(a * b); }

int inv929(int a) {
    a = mod929(a);
    if (a == 0) {
        return 0;
    }
    int base = a;
    int exp = kMod929 - 2;
    int res = 1;
    while (exp > 0) {
        if (exp & 1) {
            res = mul929(res, base);
        }
        base = mul929(base, base);
        exp >>= 1;
    }
    return res;
}

int eval929(const Poly &p, int x) {
    int res = 0;
    for (int c : p) {
        res = add929(mul929(res, x), c);
    }
    return res;
}

Poly add_poly929(const Poly &a, const Poly &b) {
    const size_t n = std::max(a.size(), b.size());
    Poly r(n, 0);
    for (size_t i = 0; i < a.size(); ++i) {
        r[n - a.size() + i] = add929(r[n - a.size() + i], a[i]);
    }
    for (size_t i = 0; i < b.size(); ++i) {
        r[n - b.size() + i] = add929(r[n - b.size() + i], b[i]);
    }
    poly_trim(r);
    return r;
}

Poly sub_poly929(const Poly &a, const Poly &b) {
    const size_t n = std::max(a.size(), b.size());
    Poly r(n, 0);
    for (size_t i = 0; i < a.size(); ++i) {
        r[n - a.size() + i] = add929(r[n - a.size() + i], a[i]);
    }
    for (size_t i = 0; i < b.size(); ++i) {
        r[n - b.size() + i] = sub929(r[n - b.size() + i], b[i]);
    }
    poly_trim(r);
    return r;
}

Poly mul_poly929(const Poly &a, const Poly &b) {
    if (poly_deg(a) < 0 || poly_deg(b) < 0) {
        return {0};
    }
    Poly r(a.size() + b.size() - 1u, 0);
    for (size_t i = 0; i < a.size(); ++i) {
        if (a[i] == 0) {
            continue;
        }
        for (size_t j = 0; j < b.size(); ++j) {
            r[i + j] = add929(r[i + j], mul929(a[i], b[j]));
        }
    }
    poly_trim(r);
    return r;
}

Poly scale_poly929(const Poly &p, int s) {
    if (mod929(s) == 0) {
        return {0};
    }
    Poly r(p.size(), 0);
    for (size_t i = 0; i < p.size(); ++i) {
        r[i] = mul929(p[i], s);
    }
    poly_trim(r);
    return r;
}

struct Gf929Tables {
    int exp_t[kMod929];
    int log_t[kMod929];
    Gf929Tables() {
        int x = 1;
        for (int i = 0; i < kMod929; ++i) {
            exp_t[i] = x;
            x = mul929(x, 3);
        }
        log_t[0] = 0;
        for (int i = 0; i < kMod929 - 1; ++i) {
            log_t[exp_t[i]] = i;
        }
    }
};

const Gf929Tables &gf929() {
    static const Gf929Tables t;
    return t;
}

} // namespace

bool rs_decode_gf2m(const GfField &field, std::vector<int> &codewords, int ec_count) {
    const int n = static_cast<int>(codewords.size());
    if (ec_count <= 0 || n <= ec_count || n >= field.size()) {
        return false;
    }

    Poly poly = codewords;
    poly_trim(poly);

    // Compute syndromes: S_i = poly(alpha^(i + generator_base))
    Poly syndromes(static_cast<size_t>(ec_count), 0);
    bool no_error = true;
    for (int i = 0; i < ec_count; ++i) {
        const int eval = poly_eval_gf2m(field, poly, field.exp(i + field.generator_base()));
        syndromes[static_cast<size_t>(ec_count - 1 - i)] = eval;
        if (eval != 0) {
            no_error = false;
        }
    }
    if (no_error) {
        return true;
    }

    // x^ec_count
    Poly x_ec(static_cast<size_t>(ec_count) + 1u, 0);
    x_ec[0] = 1;

    Poly sigma;
    Poly omega;
    if (!poly_euclid_gf2m(field, x_ec, syndromes, ec_count, sigma, omega)) {
        return false;
    }

    const int num_errors = poly_deg(sigma);
    if (num_errors <= 0 || num_errors * 2 > ec_count) {
        return false;
    }

    // Chien search for roots of sigma: sigma(alpha^(-i)) == 0
    std::vector<int> error_locations;
    error_locations.reserve(static_cast<size_t>(num_errors));
    for (int i = 1; i < field.size() && static_cast<int>(error_locations.size()) < num_errors;
         ++i) {
        if (poly_eval_gf2m(field, sigma, i) == 0) {
            error_locations.push_back(field.inv(i));
        }
    }
    if (static_cast<int>(error_locations.size()) != num_errors) {
        return false;
    }

    // Forney's algorithm
    for (int xi : error_locations) {
        const int xi_inv = field.inv(xi);
        int denom = 1;
        for (int xj : error_locations) {
            if (xj != xi) {
                denom = field.mul(denom, 1 ^ field.mul(xj, xi_inv));
            }
        }
        int mag = field.mul(poly_eval_gf2m(field, omega, xi_inv), field.inv(denom));
        if (field.generator_base() != 0) {
            mag = field.mul(mag, xi_inv);
        }
        const int pos = n - 1 - field.log(xi);
        if (pos < 0 || pos >= n) {
            return false;
        }
        codewords[static_cast<size_t>(pos)] ^= mag;
    }

    // Post-correction syndrome verification
    Poly verified = codewords;
    poly_trim(verified);
    for (int i = 0; i < ec_count; ++i) {
        if (poly_eval_gf2m(field, verified, field.exp(i + field.generator_base())) != 0) {
            return false;
        }
    }
    return true;
}

bool rs_decode_mod929(std::vector<int> &codewords, int ec_count, const std::vector<int> &erasures) {
    const int n = static_cast<int>(codewords.size());
    if (ec_count <= 0 || n <= ec_count || n > kMod929) {
        return false;
    }
    if (static_cast<int>(erasures.size()) > ec_count) {
        return false;
    }
    const auto &t = gf929();

    Poly poly = codewords;
    poly_trim(poly);

    Poly syndrome_coeffs(static_cast<size_t>(ec_count), 0);
    bool error_found = false;
    for (int i = 1; i <= ec_count; ++i) {
        const int eval = eval929(poly, t.exp_t[i]);
        syndrome_coeffs[static_cast<size_t>(ec_count - i)] = eval;
        if (eval != 0) {
            error_found = true;
        }
    }
    if (!error_found) {
        return true;
    }

    const int num_erasures = static_cast<int>(erasures.size());
    Poly known_errors = {1};
    for (int erasure : erasures) {
        if (erasure < 0 || erasure >= n) {
            return false;
        }
        const int b = t.exp_t[n - 1 - erasure];
        Poly term = {sub929(0, b), 1}; // (1 - b*x)
        known_errors = mul_poly929(known_errors, term);
    }

    poly_trim(syndrome_coeffs);
    Poly s_tilde = mul_poly929(syndrome_coeffs, known_errors);
    if (static_cast<int>(s_tilde.size()) > ec_count) {
        s_tilde.erase(s_tilde.begin(), s_tilde.end() - ec_count);
    }
    poly_trim(s_tilde);
    Poly x_ec(static_cast<size_t>(ec_count) + 1u, 0);
    x_ec[0] = 1;

    // Euclidean algorithm over GF(929) for erasures + unknown errors (2e + s <= ec_count)
    const int stop_deg = (ec_count + num_erasures) / 2;
    Poly r_last = x_ec;
    Poly r = s_tilde;
    if (poly_deg(r_last) < poly_deg(r)) {
        std::swap(r_last, r);
    }
    Poly t_last = {0};
    Poly tp = {1};
    int guard = 0;
    while (poly_deg(r) >= stop_deg) {
        if (++guard > ec_count + 4) {
            return false;
        }
        poly_trim(r_last);
        poly_trim(r);
        if (poly_deg(r) < 0 || r[0] == 0) {
            return false;
        }
        const int r_deg = poly_deg(r);
        const int lead_inv = inv929(r[0]);
        Poly q = {0};
        while (poly_deg(r_last) >= r_deg && poly_deg(r_last) >= 0) {
            const int prev_deg = poly_deg(r_last);
            const int diff = prev_deg - r_deg;
            const int scale = mul929(r_last[0], lead_inv);
            Poly term(static_cast<size_t>(diff) + 1u, 0);
            term[0] = scale;
            q = add_poly929(q, term);
            Poly sub(r.size() + static_cast<size_t>(diff), 0);
            for (size_t i = 0; i < r.size(); ++i) {
                sub[i] = mul929(r[i], scale);
            }
            r_last = sub_poly929(r_last, sub);
            if (poly_deg(r_last) >= prev_deg) {
                return false;
            }
        }
        const Poly next_t = sub_poly929(t_last, mul_poly929(q, tp));
        t_last = std::move(tp);
        tp = next_t;
        std::swap(r_last, r);
    }

    const int unknown_errors = poly_deg(tp);
    if (unknown_errors < 0 || 2 * unknown_errors + num_erasures > ec_count) {
        return false;
    }

    // Combined locator polynomial: sigma(x) = sigma_err(x) * erasure_locator(x)
    Poly sigma_full = mul_poly929(tp, known_errors);
    const int sigma0 = sigma_full.back();
    if (sigma0 == 0) {
        return false;
    }
    const int scale = inv929(sigma0);
    const Poly sigma = scale_poly929(sigma_full, scale);
    const Poly omega = scale_poly929(r, scale);

    const int num_errors = poly_deg(sigma);
    if (num_errors <= 0 || num_errors > ec_count) {
        return false;
    }

    // Find error locations
    std::vector<int> locations;
    locations.reserve(static_cast<size_t>(num_errors));
    for (int i = 1; i < kMod929 && static_cast<int>(locations.size()) < num_errors; ++i) {
        if (eval929(sigma, i) == 0) {
            locations.push_back(inv929(i));
        }
    }
    if (static_cast<int>(locations.size()) != num_errors) {
        return false;
    }

    // Formal derivative of sigma: sigma'(x)
    const int s_deg = poly_deg(sigma);
    Poly sigma_prime(static_cast<size_t>(s_deg), 0);
    for (int i = 0; i < s_deg; ++i) {
        sigma_prime[static_cast<size_t>(i)] = mul929(sigma[static_cast<size_t>(i)], s_deg - i);
    }
    poly_trim(sigma_prime);

    for (int xi : locations) {
        const int xi_inv = inv929(xi);
        const int num = sub929(0, eval929(omega, xi_inv));
        const int den = eval929(sigma_prime, xi_inv);
        if (den == 0) {
            return false;
        }
        const int mag = mul929(num, inv929(den));
        const int pos = n - 1 - t.log_t[xi];
        if (pos < 0 || pos >= n) {
            return false;
        }
        codewords[static_cast<size_t>(pos)] = sub929(codewords[static_cast<size_t>(pos)], mag);
    }

    // Verify all syndromes are zero
    Poly verified = codewords;
    poly_trim(verified);
    for (int i = 1; i <= ec_count; ++i) {
        if (eval929(verified, t.exp_t[i]) != 0) {
            return false;
        }
    }
    return true;
}

bool rs_decode_mod113(std::vector<int> &codewords, int ec_count, const std::vector<int> &erasures) {
    static constexpr int kMod = 113;
    const int n = static_cast<int>(codewords.size());
    if (ec_count <= 0 || n <= ec_count || n > kMod) {
        return false;
    }
    const int num_erasures = static_cast<int>(erasures.size());
    if (num_erasures > ec_count) {
        return false;
    }

    auto mod_p = [](int x) {
        int r = x % kMod;
        return r < 0 ? r + kMod : r;
    };
    auto add_p = [&](int a, int b) { return mod_p(a + b); };
    auto sub_p = [&](int a, int b) { return mod_p(a - b); };
    auto mul_p = [&](int a, int b) { return mod_p(a * b); };
    auto inv_p = [&](int a) {
        a = mod_p(a);
        if (a == 0) {
            return 0;
        }
        int base = a, exp = kMod - 2, res = 1;
        while (exp > 0) {
            if (exp & 1) {
                res = mul_p(res, base);
            }
            base = mul_p(base, base);
            exp >>= 1;
        }
        return res;
    };
    auto eval_p = [&](const Poly &p, int x) {
        int res = 0;
        for (int c : p) {
            res = add_p(mul_p(res, x), c);
        }
        return res;
    };
    auto add_poly_p = [&](const Poly &a, const Poly &b) {
        const size_t sz = std::max(a.size(), b.size());
        Poly r(sz, 0);
        for (size_t i = 0; i < a.size(); ++i) {
            r[sz - a.size() + i] = add_p(r[sz - a.size() + i], a[i]);
        }
        for (size_t i = 0; i < b.size(); ++i) {
            r[sz - b.size() + i] = add_p(r[sz - b.size() + i], b[i]);
        }
        poly_trim(r);
        return r;
    };
    auto sub_poly_p = [&](const Poly &a, const Poly &b) {
        const size_t sz = std::max(a.size(), b.size());
        Poly r(sz, 0);
        for (size_t i = 0; i < a.size(); ++i) {
            r[sz - a.size() + i] = add_p(r[sz - a.size() + i], a[i]);
        }
        for (size_t i = 0; i < b.size(); ++i) {
            r[sz - b.size() + i] = sub_p(r[sz - b.size() + i], b[i]);
        }
        poly_trim(r);
        return r;
    };
    auto mul_poly_p = [&](const Poly &a, const Poly &b) {
        if (poly_deg(a) < 0 || poly_deg(b) < 0) {
            return Poly{0};
        }
        Poly r(a.size() + b.size() - 1u, 0);
        for (size_t i = 0; i < a.size(); ++i) {
            if (a[i] == 0) {
                continue;
            }
            for (size_t j = 0; j < b.size(); ++j) {
                r[i + j] = add_p(r[i + j], mul_p(a[i], b[j]));
            }
        }
        poly_trim(r);
        return r;
    };
    auto scale_poly_p = [&](const Poly &p, int s) {
        if (mod_p(s) == 0) {
            return Poly{0};
        }
        Poly r(p.size(), 0);
        for (size_t i = 0; i < p.size(); ++i) {
            r[i] = mul_p(p[i], s);
        }
        poly_trim(r);
        return r;
    };

    int exp_t[kMod];
    int log_t[kMod] = {};
    for (int i = 0, x = 1; i < kMod; ++i) {
        exp_t[i] = x;
        x = mul_p(x, 3);
    }
    for (int i = 0; i < kMod - 1; ++i) {
        log_t[exp_t[i]] = i;
    }

    Poly poly = codewords;
    poly_trim(poly);
    Poly syn(static_cast<size_t>(ec_count), 0);
    bool has_err = false;
    for (int i = 1; i <= ec_count; ++i) {
        const int v = eval_p(poly, exp_t[i]);
        syn[static_cast<size_t>(ec_count - i)] = v;
        if (v != 0) {
            has_err = true;
        }
    }
    if (!has_err) {
        return true;
    }

    Poly known = {1};
    for (int er : erasures) {
        if (er < 0 || er >= n) {
            return false;
        }
        const int b = exp_t[n - 1 - er];
        known = mul_poly_p(known, {sub_p(0, b), 1});
    }

    poly_trim(syn);
    Poly s_tilde = mul_poly_p(syn, known);
    if (static_cast<int>(s_tilde.size()) > ec_count) {
        s_tilde.erase(s_tilde.begin(), s_tilde.end() - ec_count);
    }
    poly_trim(s_tilde);
    Poly x_ec(static_cast<size_t>(ec_count) + 1u, 0);
    x_ec[0] = 1;

    const int stop_deg = (ec_count + num_erasures) / 2;
    Poly r_last = x_ec;
    Poly r = s_tilde;
    if (poly_deg(r_last) < poly_deg(r)) {
        std::swap(r_last, r);
    }
    Poly t_last = {0};
    Poly tp = {1};
    int guard = 0;
    while (poly_deg(r) >= stop_deg) {
        if (++guard > ec_count + 4) {
            return false;
        }
        poly_trim(r_last);
        poly_trim(r);
        if (poly_deg(r) < 0 || r[0] == 0) {
            return false;
        }
        const int r_deg = poly_deg(r);
        const int lead_inv = inv_p(r[0]);
        Poly q = {0};
        while (poly_deg(r_last) >= r_deg && poly_deg(r_last) >= 0) {
            const int prev_deg = poly_deg(r_last);
            const int diff = prev_deg - r_deg;
            const int sc = mul_p(r_last[0], lead_inv);
            Poly term(static_cast<size_t>(diff) + 1u, 0);
            term[0] = sc;
            q = add_poly_p(q, term);
            Poly sub(r.size() + static_cast<size_t>(diff), 0);
            for (size_t i = 0; i < r.size(); ++i) {
                sub[i] = mul_p(r[i], sc);
            }
            r_last = sub_poly_p(r_last, sub);
            if (poly_deg(r_last) >= prev_deg) {
                return false;
            }
        }
        const Poly next_t = sub_poly_p(t_last, mul_poly_p(q, tp));
        t_last = std::move(tp);
        tp = next_t;
        std::swap(r_last, r);
    }

    const int unknown = poly_deg(tp);
    if (unknown < 0 || 2 * unknown + num_erasures > ec_count) {
        return false;
    }

    Poly sigma_full = mul_poly_p(tp, known);
    const int s0 = sigma_full.back();
    if (s0 == 0) {
        return false;
    }
    const int sc = inv_p(s0);
    const Poly sigma = scale_poly_p(sigma_full, sc);
    const Poly omega = scale_poly_p(r, sc);
    const int num_err = poly_deg(sigma);
    if (num_err <= 0 || num_err > ec_count) {
        return false;
    }

    std::vector<int> locs;
    locs.reserve(static_cast<size_t>(num_err));
    for (int i = 1; i < kMod && static_cast<int>(locs.size()) < num_err; ++i) {
        if (eval_p(sigma, i) == 0) {
            locs.push_back(inv_p(i));
        }
    }
    if (static_cast<int>(locs.size()) != num_err) {
        return false;
    }

    const int s_deg = poly_deg(sigma);
    Poly sigma_prime(static_cast<size_t>(s_deg), 0);
    for (int i = 0; i < s_deg; ++i) {
        sigma_prime[static_cast<size_t>(i)] = mul_p(sigma[static_cast<size_t>(i)], s_deg - i);
    }
    poly_trim(sigma_prime);

    for (int xi : locs) {
        const int xi_inv = inv_p(xi);
        const int num = sub_p(0, eval_p(omega, xi_inv));
        const int den = eval_p(sigma_prime, xi_inv);
        if (den == 0) {
            return false;
        }
        const int mag = mul_p(num, inv_p(den));
        const int pos = n - 1 - log_t[xi];
        if (pos < 0 || pos >= n) {
            return false;
        }
        codewords[static_cast<size_t>(pos)] = sub_p(codewords[static_cast<size_t>(pos)], mag);
    }

    Poly verified = codewords;
    poly_trim(verified);
    for (int i = 1; i <= ec_count; ++i) {
        if (eval_p(verified, exp_t[i]) != 0) {
            return false;
        }
    }
    return true;
}

} // namespace barcode::twod
