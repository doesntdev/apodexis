/* APX finite math. Shape-checked arrays keep the public ABI structural. */
static double sp_finite(double x) {
    if (!isfinite(x))
        apx_trap("non-finite math operand or result");
    return x;
}
static double sp_real(ApxValue *v) {
    require_kind(v, VFLOAT);
    return sp_finite(v->scalar.real);
}
static ApxValue *sp_num(double x) { return apx_float(sp_finite(x)); }
static ApxValue *sp_scalar(int op, ApxValue *a, ApxValue *b, ApxValue *c) {
    if (op == APX_OP_is_finite) {
        require_kind(a, VFLOAT);
        return apx_bool(isfinite(a->scalar.real));
    }
    double x = sp_real(a), y = b ? sp_real(b) : 0., z = c ? sp_real(c) : 0.;
    switch (op) {
    case APX_OP_sin:
        return sp_num(sin(x));
    case APX_OP_cos:
        return sp_num(cos(x));
    case APX_OP_tan:
        return sp_num(tan(x));
    case APX_OP_asin:
        return sp_num(asin(x));
    case APX_OP_acos:
        return sp_num(acos(x));
    case APX_OP_atan:
        return sp_num(atan(x));
    case APX_OP_sqrt:
        return sp_num(sqrt(x));
    case APX_OP_cbrt:
        return sp_num(cbrt(x));
    case APX_OP_fabs:
        return sp_num(fabs(x));
    case APX_OP_exp:
        return sp_num(exp(x));
    case APX_OP_exp2:
        return sp_num(exp2(x));
    case APX_OP_log:
        return sp_num(log(x));
    case APX_OP_log2:
        return sp_num(log2(x));
    case APX_OP_log10:
        return sp_num(log10(x));
    case APX_OP_floor:
        return sp_num(floor(x));
    case APX_OP_ceil:
        return sp_num(ceil(x));
    case APX_OP_round:
        return sp_num(round(x));
    case APX_OP_trunc:
        return sp_num(trunc(x));
    case APX_OP_sinh:
        return sp_num(sinh(x));
    case APX_OP_cosh:
        return sp_num(cosh(x));
    case APX_OP_tanh:
        return sp_num(tanh(x));
    case APX_OP_atan2:
        return sp_num(atan2(x, y));
    case APX_OP_pow:
        return sp_num(pow(x, y));
    case APX_OP_hypot:
        return sp_num(hypot(x, y));
    case APX_OP_fmod:
        return sp_num(fmod(x, y));
    case APX_OP_fmin:
        return sp_num(fmin(x, y));
    case APX_OP_fmax:
        return sp_num(fmax(x, y));
    case APX_OP_clamp:
        if (y > z)
            apx_trap("reversed clamp interval");
        return sp_num(fmax(y, fmin(x, z)));
    case APX_OP_lerp:
        return sp_num((1. - z) * x + z * y);
    default:
        apx_trap("unknown math function");
        return NULL;
    }
}
static size_t sp_size(ApxValue *v, size_t expect) {
    require_kind(v, VARRAY);
    if (!v->length || (expect && v->length != expect))
        apx_trap("invalid vector or matrix dimensions");
    return v->length;
}
static double sp_at(ApxValue *v, size_t i) { return sp_real(array_item(v, i)); }
static void sp_take(ApxValue *v, double *out, size_t n) {
    sp_size(v, n);
    for (size_t i = 0; i < n; i++)
        out[i] = sp_at(v, i);
}
static ApxValue *sp_array(const double *v, size_t n) {
    ApxValue *r = apx_array_new(n);
    for (size_t i = 0; i < n; i++)
        r->items[i] = sp_num(v[i]);
    return r;
}
static void sp_cross(const double *x, const double *y, double *v) {
    for (int i = 0; i < 3; i++) {
        int j = (i + 1) % 3, k = (i + 2) % 3;
        v[i] = x[j] * y[k] - x[k] * y[j];
    }
}
static ApxValue *sp_vector(int op, ApxValue *a, ApxValue *b) {
    size_t n = sp_size(a, op == APX_OP_vec_cross ? 3 : 0);
    if (b && op != APX_OP_vec_scale)
        sp_size(b, n);
    apx_charge(n);
    if (op == APX_OP_vec_cross) {
        double x[3], y[3], v[3];
        sp_take(a, x, 3);
        sp_take(b, y, 3);
        sp_cross(x, y, v);
        return sp_array(v, 3);
    }
    double scale = 1., k = 0.;
    if (op == APX_OP_vec_dot || op == APX_OP_vec_len || op == APX_OP_vec_distance) {
        for (size_t i = 0; i < n; i++) {
            double x = sp_at(a, i), y = b ? sp_at(b, i) : 0.;
            k = op == APX_OP_vec_dot ? k + x * y : hypot(k, x - y);
        }
        return sp_num(k);
    }
    if (op == APX_OP_vec_unit) {
        scale = 0.;
        for (size_t i = 0; i < n; i++)
            scale = fmax(scale, fabs(sp_at(a, i)));
        if (scale == 0.)
            apx_trap("zero vector has no direction");
        for (size_t i = 0; i < n; i++)
            k = hypot(k, sp_at(a, i) / scale);
    } else if (op == APX_OP_vec_scale)
        scale = sp_real(b);
    ApxValue *r = apx_array_new(n);
    for (size_t i = 0; i < n; i++) {
        double x = sp_at(a, i);
        r->items[i] = sp_num(op == APX_OP_vec_unit    ? (x / scale) / k
                             : op == APX_OP_vec_scale ? x * scale
                             : op == APX_OP_vec_add   ? x + sp_at(b, i)
                                                      : x - sp_at(b, i));
    }
    return r;
}
static size_t sp_cols(ApxValue *a) {
    size_t rows = sp_size(a, 0), n = sp_size(array_item(a, 0), 0);
    apx_charge(rows);
    for (size_t i = 1; i < rows; i++)
        sp_size(array_item(a, i), n);
    return n;
}
static double sp_cell(ApxValue *a, size_t row, size_t col) { return sp_at(a->items[row], col); }
static ApxValue *sp_inverse(ApxValue *a, size_t n) {
    if (n != a->length)
        apx_trap("inverse requires square matrix");
    size_check(n, sizeof(double *));
    double **m = allocate(n * sizeof *m);
    size_check(n, 2 * sizeof(double));
    for (size_t i = 0; i < n; i++) {
        apx_charge(n);
        m[i] = allocate(2 * n * sizeof(double));
        m[i][i + n] = 1.;
        for (size_t j = 0; j < n; j++)
            m[i][j] = sp_cell(a, i, j);
    }
    for (size_t col = 0; col < n; col++) {
        size_t p = col;
        apx_charge(n);
        for (size_t i = col + 1; i < n; i++)
            if (fabs(m[i][col]) > fabs(m[p][col]))
                p = i;
        double *swap = m[p];
        m[p] = m[col];
        m[col] = swap;
        double pivot = m[col][col];
        if (pivot == 0.)
            apx_trap("singular matrix");
        for (size_t j = 0; j < 2 * n; j++)
            m[col][j] = sp_finite(m[col][j] / pivot);
        for (size_t i = 0; i < n; i++)
            if (i != col) {
                apx_charge(2 * n);
                double s = m[i][col];
                for (size_t j = 0; j < 2 * n; j++)
                    m[i][j] = sp_finite(m[i][j] - s * m[col][j]);
            }
    }
    ApxValue *r = apx_array_new(n);
    for (size_t i = 0; i < n; i++)
        r->items[i] = sp_array(m[i] + n, n);
    return r;
}
static ApxValue *sp_matrix(int op, ApxValue *a, ApxValue *b) {
    int id = op == APX_OP_mat_identity, vec = op == APX_OP_mat_vec,
        trans = op == APX_OP_mat_transpose;
    if (id && integer(a) <= 0)
        apx_trap("positive matrix size required");
    size_t n = id ? (size_t)integer(a) : sp_cols(a);
    if (op == APX_OP_mat_inverse)
        return sp_inverse(a, n);
    if (b)
        sp_size(b, n);
    size_t rows = id || trans ? n : a->length, cols = vec     ? 1
                                                      : id    ? n
                                                      : trans ? a->length
                                                              : sp_cols(b);
    ApxValue *r = apx_array_new(rows);
    for (size_t i = 0; i < rows; i++) {
        ApxValue *row = vec ? r : apx_array_new(cols);
        if (!vec)
            r->items[i] = row;
        apx_charge(cols);
        for (size_t j = 0; j < cols; j++) {
            double sum = 0.;
            if (id)
                sum = (double)(i == j);
            else if (trans)
                sum = sp_cell(a, j, i);
            else {
                apx_charge(n);
                for (size_t k = 0; k < n; k++)
                    sum += sp_cell(a, i, k) * (vec ? sp_at(b, k) : sp_cell(b, k, j));
            }
            row->items[vec ? i : j] = sp_num(sum);
        }
    }
    return r;
}
static double sp_dot(const double *a, const double *b, int n) {
    double s = 0.;
    for (int i = 0; i < n; i++)
        s += a[i] * b[i];
    return s;
}
static double sp_normalize(double *a, int n) {
    double s = 0.;
    for (int i = 0; i < n; i++)
        s = fmax(s, fabs(a[i]));
    if (!s)
        apx_trap("zero axis or quaternion");
    for (int i = 0; i < n; i++)
        a[i] /= s;
    double norm = sqrt(sp_dot(a, a, n));
    for (int i = 0; i < n; i++)
        a[i] /= norm;
    return s * norm;
}
static void sp_mul(const double *a, const double *b, double *r) {
    sp_cross(a, b, r);
    for (int i = 0; i < 3; i++)
        r[i] += a[i] * b[3] + b[i] * a[3];
    r[3] = a[3] * b[3] - sp_dot(a, b, 3);
}
static ApxValue *sp_quat(int op, ApxValue *a, ApxValue *b, ApxValue *c) {
    double x[4] = {0}, y[4] = {0}, q[4] = {0};
    apx_charge(4);
    if (op == APX_OP_quat_axis) {
        sp_take(a, q, 3);
        sp_normalize(q, 3);
        double half = sp_real(b) * .5;
        for (int i = 0; i < 3; i++)
            q[i] *= sin(half);
        q[3] = cos(half);
    } else if (op == APX_OP_quat_euler) {
        sp_take(a, x, 3);
        q[3] = 1.;
        for (int i = 0; i < 3; i++) {
            double axis[4] = {0};
            axis[i] = sin(.5 * x[i]);
            axis[3] = cos(.5 * x[i]);
            sp_mul(axis, q, y);
            memcpy(q, y, sizeof q);
        }
    } else if (op == APX_OP_quat_from_to) {
        sp_take(a, x, 3);
        sp_take(b, y, 3);
        sp_normalize(x, 3);
        sp_normalize(y, 3);
        sp_cross(x, y, q);
        q[3] = 1. + sp_dot(x, y, 3);
        if (q[3] < 1e-14) {
            int j = 0;
            for (int i = 1; i < 3; i++)
                if (fabs(x[i]) < fabs(x[j]))
                    j = i;
            double basis[3] = {0};
            basis[j] = 1.;
            sp_cross(x, basis, q);
            q[3] = 0.;
        }
        sp_normalize(q, 4);
    } else {
        sp_take(a, x, 4);
        if (op == APX_OP_quat_mul) {
            sp_take(b, y, 4);
            sp_mul(x, y, q);
            return sp_array(q, 4);
        }
        double norm = sp_normalize(x, 4);
        if (op == APX_OP_quat_inv) {
            for (int i = 0; i < 4; i++)
                q[i] = (i == 3 ? x[i] : -x[i]) / sp_finite(norm);
        } else if (op == APX_OP_quat_slerp) {
            sp_take(b, y, 4);
            sp_normalize(y, 4);
            double t = sp_real(c), dot = sp_dot(x, y, 4);
            if (t < 0. || t > 1.)
                apx_trap("slerp parameter outside [0,1]");
            if (dot < 0.) {
                dot = -dot;
                for (int i = 0; i < 4; i++)
                    y[i] = -y[i];
            }
            double s = 1. - t;
            if (dot < .9995) {
                double a0 = acos(dot), div = sin(a0);
                s = sin(a0 * s) / div;
                t = sin(a0 * t) / div;
            }
            for (int i = 0; i < 4; i++)
                q[i] = s * x[i] + t * y[i];
            sp_normalize(q, 4);
        } else {
            double u = x[0], v = x[1], w = x[2], h = x[3];
            double m[3][3] = {{1 - 2 * (v * v + w * w), 2 * (u * v - w * h), 2 * (u * w + v * h)},
                              {2 * (u * v + w * h), 1 - 2 * (u * u + w * w), 2 * (v * w - u * h)},
                              {2 * (u * w - v * h), 2 * (v * w + u * h), 1 - 2 * (u * u + v * v)}};
            ApxValue *r = apx_array_new(3);
            if (op == APX_OP_quat_rotate)
                sp_take(b, y, 3);
            for (int i = 0; i < 3; i++)
                r->items[i] =
                    op == APX_OP_quat_rotate ? sp_num(sp_dot(m[i], y, 3)) : sp_array(m[i], 3);
            return r;
        }
    }
    return sp_array(q, 4);
}
static ApxValue *std_spatial(int op, ApxValue *a, ApxValue *b, ApxValue *c) {
    if (op <= APX_OP_is_finite)
        return sp_scalar(op, a, b, c);
    if (op >= APX_OP_vec_add && op <= APX_OP_vec_cross)
        return sp_vector(op, a, b);
    if (op >= APX_OP_mat_identity && op <= APX_OP_mat_inverse)
        return sp_matrix(op, a, b);
    if (op >= APX_OP_quat_axis && op <= APX_OP_quat_slerp)
        return sp_quat(op, a, b, c);
    apx_trap("unknown spatial operation");
    return NULL;
}
