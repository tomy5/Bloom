import Foundation

// Two non-overlapping doubles. FMA captures the residual of the high product.
struct Real {
    let h, l: Double
    init(_ a: Double, _ b: Double = 0) {
        h = a+b
        let v = h-a
        l = (a-(h-v))+(b-v)
    }
    static func + (a: Self,b: Self) -> Self {
        let s = Self(a.h,b.h)
        return Self(s.h,s.l+(a.l+b.l))
    }
    static prefix func - (a: Self) -> Self { Self(-a.h,-a.l) }
    static func * (a: Self,b: Self) -> Self {
        let p = a.h*b.h
        return Self(p,(-p).addingProduct(a.h,b.h)+(a.h*b.l+a.l*b.h))
    }
}
struct C {
    var x = Real(0), y = Real(0)
    var norm: Double { x.h*x.h+y.h*y.h }
    static func + (a: Self,b: Self) -> Self { Self(x:a.x+b.x,y:a.y+b.y) }
    static func * (a: Self,b: Self) -> Self {
        Self(x:a.x*b.x + -(a.y*b.y), y:a.x*b.y+a.y*b.x)
    }
}
struct Journey {
    let center: C
    let orbit: [SIMD2<Float>]
    let phase: Float
    let period: Int
    let steps: Int
}

enum Explorer {
    // Solve Z[n] = -Z[n-p]. The following iterate enters a cycle.
    // Only keep repelling cycles, then wrap the reference instead of
    // accumulating rounding errors on an unstable orbit.
    static func solve(_ seed: C, _ n: Int, _ p: Int) -> Journey? {
        var c = seed
        let one = C(x:Real(1))
        for _ in 0..<22 {
            var z = C(), d = C(), a = C(), b = C()
            var points = [SIMD2<Float>.zero]
            var multiplier = 1.0
            for i in 1...n {
                d = (z+z)*d+one
                z = z*z+c
                guard z.norm < 1e12 else { return nil }
                if i == n-p { a=z; b=d }
                if i > n-p { multiplier *= 4*z.norm }
                points.append(.init(Float(z.x.h),Float(z.y.h)))
            }
            let f = z+a, g = d+b
            guard g.norm > 0 else { return nil }
            let dx = (f.x.h*g.x.h+f.y.h*g.y.h)/g.norm
            let dy = (f.y.h*g.x.h-f.x.h*g.y.h)/g.norm
            if dx*dx+dy*dy < 1e-55 {
                guard multiplier > pow(1.095,Double(2*p)), multiplier < pow(2.95,Double(2*p)),
                      f.norm < 1e-27, z.norm > 1e-9 else { return nil }
                for i in (n+1)...1024 { points.append(points[i-p]) }
                return Journey(center:c, orbit:points, phase:.random(in:0...6.28),period:p,steps:n)
            }
            c = c+C(x:Real(-dx),y:Real(-dy))
        }
        return nil
    }

    // Reject nearly featureless regions at two scales. Count distinct
    // escape bands and check how much of the sample grid escapes.
    static func detailed(_ c:C, span:Double) -> Bool {
        var bands=Set<Int>()
        var escaped=0
        for i in 0..<64 {
            let point=c+C(x:Real((Double(i%8)-3.5)*span/8),y:Real((Double(i/8)-3.5)*span/8))
            var z=C()
            for k in 1...650 {
                z=z*z+point
                if z.norm>256 {
                    bands.insert(k)
                    escaped+=1
                    break
                }
            }
        }
        return escaped>=30 && bands.count>=12
    }

    static func search(avoiding recent: [C]) -> Journey {
        let regions = [(-0.745,0.12,0.06),(-1.25,0.08,0.13),(-0.16,1.03,0.09),
                       (0.32,0.5,0.15),(-1.77,0.02,0.05),(-0.52,0.55,0.13),
                       (-0.10,0.85,0.16),(-0.91,0.27,0.12)]
        for _ in 0..<18000 {
            let (x,y,r) = regions.randomElement()!
            let u = x+Double.random(in: -r...r), v = y+Double.random(in: -r...r)
            var a = 0.0, b = 0.0
            for k in 1...130 {
                (a,b) = (a*a-b*b+u,2*a*b+v)
                if a*a+b*b > 4 {
                    if k > 20, let j = solve(C(x:Real(u),y:Real(v)),k-2,Int.random(in:2...12)),
                       !recent.contains(where: { hypot($0.x.h-j.center.x.h,$0.y.h-j.center.y.h) < 0.012 }),
                       detailed(j.center,span:1e-6), detailed(j.center,span:1e-20) {
                        return j
                    }
                    break
                }
            }
        }
        return solve(C(y:Real(1)),3,2)!
    }
}
