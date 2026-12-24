# Numerical contract

[Documentation](README.md) | [API reference](api.md) | [Usage](usage.md)

## Contents

- [Shared assumptions](#shared-assumptions)
- [Q-format](#q-format)
- [Scaled quantization](#scaled-quantization)
- [Range quantization](#range-quantization)
- [Runtime method selection](#runtime-method-selection)

## Shared assumptions

Supported code representations are signed/unsigned 8-, 16-, and 32-bit
standard fixed-width integers. Supported real types are IEEE binary32
(`float`) and binary64 (`double`). Use the default round-to-nearest-even
floating-point environment with gradual underflow. Fast-math and
flush-to-zero modes are outside the numerical contract.

Let $q$ be an integer code, $x$ the real input, $l,h$ the inclusive
integer endpoints, and $D(q)$ the decoded value. The code range must
satisfy $l<h$. Strict encoding accepts the closed interval

$$
D(l)\leq x\leq D(h).
$$

Saturating encoding clamps finite values outside this interval to $l$
or $h$. Both modes reject NaN and infinity. Encoding the decoded
endpoints themselves returns exactly their corresponding codes.
Decoding checks the incoming integer against the representation and
configured range before narrowing.

The integer quantization rule is nearest integer with ties away from zero:

$$
R(z)=\operatorname{sgn}(z)
     \left\lfloor |z|+\frac12\right\rfloor.
$$

For example, $R(-1.5)=-2$ and $R(1.5)=2$. This is distinct from the
round-to-nearest-even mode used for floating-point arithmetic.

In the formulas below, $\operatorname{fl}(\cdot)$ denotes rounding
an operation to the quantizer's real type. The formulas with
$\operatorname{fl}$ describe the operation order; they do not mean
that evaluation is performed with arbitrary precision. In particular,
the nominal grid is not necessarily exactly representable.

## Q-format

With fractional bit count $F$:

$$
s=2^{-F},\quad D(q)=q\,s,\quad Q(x)=R(x/s).
$$

For interior inputs the code is clamped to $[l,h]$ after rounding.
Both the step and its inverse are represented by powers of two; encoding
uses multiplication by $2^F$ rather than division.

The factory `make_q<Rep, Real = float>(F, codes = {})` requires
an integer $F\geq 0$. Let $p$ be the real type's significand precision in
bits (24 for float and 53 for double) and $E$ its
`std::numeric_limits<Real>::max_exponent` (128 or 1024). The grid
requires

$$
0\leq F<E,\qquad -2^p\leq l<h\leq 2^p.
$$

The step, its inverse, and the decoded endpoints must be finite;
the step is positive and the decoded endpoints strictly increasing.
The accepted codes and their decoded values are exact on the binary grid.

## Scaled quantization

The nominal grid with scale $s>0$ and offset $b$ is

$$
D(q)=q\,s+b,\qquad Q(x)=R\left(\frac{x-b}{s}\right).
$$

For example, `make_scaled<std::int16_t>(0.125f, -1.0f)` gives
$D(0)=-1$, $D(20)=1.5$. Actual interior conversion uses

$$
\begin{aligned}
D(q)&=\operatorname{fl}\bigl(\operatorname{fl}(q\,s)+b\bigr),\\
z&=\operatorname{fl}\left(\frac{\operatorname{fl}(x-b)}{s}\right),\\
Q(x)&=\operatorname{clamp}(R(z),l,h).
\end{aligned}
$$

The product and addition are rounded separately, including when the
caller's build enables FMA contraction. The scale and offset must
be finite. The grid is further restricted by coordinate precision and
headroom. Define $M$ as the real type's maximum finite value,
$\epsilon$ as its machine epsilon, and $\eta$ as its smallest positive
subnormal. The checks use

$$
\begin{aligned}
c&=\max(|l|,|h|),& c&\leq 2^{p-1},\\
|b|&\leq M/4,& s&\leq (M/4)/c,\\
m&=\max(|D(l)|,|D(h)|,|b|),&
s&\geq \max(4\eta,4\epsilon m).
\end{aligned}
$$

These bounds are evaluated in the configured real type, and decoded
endpoints must be finite and strictly increasing. They reject grids
where there is insufficient representable spacing or arithmetic
headroom. Unlike Q-format, scaled quantization does not guarantee
exact reconstruction or perfect code round-trips for every accepted grid.

## Range quantization

Let $a,b$ be the supplied finite real endpoints with $a<b$. The nominal
grid uses the integer span $n=h-l$, real width $w=b-a$ and resolution $s=w/n$:

$$
D(q)=a+\frac{q-l}{n}w,\qquad
Q(x)=R\left(l+\frac{x-a}{w}n\right).
$$

For example, `make_range<std::uint16_t>(0.0f, 3.3f, {0, 4095})`
maps an ideal 12-bit ADC to the supplied endpoints, with nominal
resolution $3.3/4095$ V/code.

The endpoints are returned exactly as supplied, including signed zero.
For the interior, the implementation computes the integer span and
code differences before conversion to the real type. With rounded
width $w=\operatorname{fl}(b-a)$,

$$
\begin{aligned}
t&=\operatorname{fl}\left(\frac{q-l}{n}\right),\\
D(q)&=\operatorname{fl}\bigl(\operatorname{fl}(t\,w)+a\bigr),\\
z&=\operatorname{fl}\left(
    \operatorname{fl}\left(\frac{\operatorname{fl}(x-a)}{w}\right)n
    \right).
\end{aligned}
$$

The final integer code is rounded from $l+z$, not from $z$ alone.
Specifically, the algorithm splits $z$ into its integer and fractional
parts before adding the lower code in integer arithmetic. For fractional
part 0.5, it selects the code further from zero. This avoids losing
precision by first converting a large integer lower endpoint to the
real type. Thus a narrow high-valued code interval can be supported
even when using float.

With the same $M,\epsilon,\eta,p$ definitions as above, the checks use

$$
\begin{aligned}
n&\leq 2^{p-1},\\
|a|,|b|&\leq M/4,\\
s&=\operatorname{fl}(w/n),\\
s&\geq\max(4\eta,4\epsilon\max(|a|,|b|,w)).
\end{aligned}
$$

The width and resolution must also be finite, and the width positive.
The bounds are evaluated in the configured real type. As with scaled
quantization, representative grids round-trip in tests, but exact
reconstruction or perfect round-trips for all accepted grids are not
promised.

## Runtime method selection

The dynamic quantizer holds a validated concrete quantizer by value and
delegates to its operations. The numerical contract is that of the
active concrete method; switching methods does not introduce a
different rounding rule.

All operations are constexpr and do not require dynamic allocation,
exceptions or RTTI. See the [API reference](api.md) for failure codes
and supported input types.
