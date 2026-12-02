package main

import (
	"errors"
	"math"
)

type pedVector [3]float64

func (a pedVector) add(b pedVector) pedVector {
	return pedVector{a[0] + b[0], a[1] + b[1], a[2] + b[2]}
}
func (a pedVector) sub(b pedVector) pedVector {
	return pedVector{a[0] - b[0], a[1] - b[1], a[2] - b[2]}
}
func (a pedVector) mul(s float64) pedVector { return pedVector{a[0] * s, a[1] * s, a[2] * s} }
func (a pedVector) dot(b pedVector) float64 { return a[0]*b[0] + a[1]*b[1] + a[2]*b[2] }
func (a pedVector) cross(b pedVector) pedVector {
	return pedVector{a[1]*b[2] - a[2]*b[1], a[2]*b[0] - a[0]*b[2], a[0]*b[1] - a[1]*b[0]}
}
func (a pedVector) length() float64 { return math.Sqrt(a.dot(a)) }
func readPedVector(raw []byte) pedVector {
	return pedVector{float64(math.Float32frombits(le.Uint32(raw))), float64(math.Float32frombits(le.Uint32(raw[4:]))), float64(math.Float32frombits(le.Uint32(raw[8:])))}
}
func writePedVector(raw []byte, v pedVector) {
	for j := 0; j < 3; j++ {
		le.PutUint32(raw[j*4:], math.Float32bits(float32(v[j])))
	}
}
func skinOrigins(skin rwPart, n int, ids map[uint32]byte) (map[uint32]pedVector, error) {
	start := 4 + int(skin.data[1]) + n*20
	out := map[uint32]pedVector{}
	for id, index := range ids {
		at := start + int(index)*64
		if int(index) >= int(skin.data[0]) || at+64 > len(skin.data) {
			return nil, errors.New("bone matrix index out of bounds")
		}
		var m [16]float64
		for j := range m {
			m[j] = float64(math.Float32frombits(le.Uint32(skin.data[at+j*4:])))
			if math.IsNaN(m[j]) || math.IsInf(m[j], 0) {
				return nil, errors.New("non-finite bone matrix")
			}
		}
		// SA stores row-vector inverse bind matrices (rigid transforms).
		out[id] = pedVector{-(m[12]*m[0] + m[13]*m[1] + m[14]*m[2]), -(m[12]*m[4] + m[13]*m[5] + m[14]*m[6]), -(m[12]*m[8] + m[13]*m[9] + m[14]*m[10])}
	}
	return out, nil
}
func rotatePedVector(v, a, b pedVector) pedVector {
	la, lb := a.length(), b.length()
	if la < .01 || lb < .01 {
		return v
	}
	a = a.mul(1 / la)
	b = b.mul(1 / lb)
	axis := a.cross(b)
	cosine := a.dot(b)
	if cosine > .999999 {
		return v
	}
	if cosine < -0.999999 {
		axis = a.cross(pedVector{1, 0, 0})
		if axis.length() < .01 {
			axis = a.cross(pedVector{0, 1, 0})
		}
		axis = axis.mul(1 / axis.length())
		return axis.mul(2 * axis.dot(v)).sub(v)
	}
	// Rodrigues without explicitly computing angle/sine.
	return v.add(axis.cross(v)).add(axis.cross(axis.cross(v)).mul(1 / (1 + cosine)))
}
func retargetPedGeometry(props []rwPart, skin rwPart, n int, oldSkin rwPart, oldN int, newIDs, oldIDs map[uint32]byte) error {
	source, e := skinOrigins(skin, n, newIDs)
	if e != nil {
		return e
	}
	target, e := skinOrigins(oldSkin, oldN, oldIDs)
	if e != nil {
		return e
	}
	reverse := map[byte]uint32{}
	for id, index := range newIDs {
		reverse[index] = id
	}
	next := map[uint32]uint32{2: 3, 3: 4, 4: 5, 5: 6, 22: 23, 23: 24, 24: 25, 32: 33, 33: 34, 34: 35, 41: 42, 42: 43, 43: 44, 51: 52, 52: 53, 53: 54}
	for p := range props {
		if props[p].kind != 1 {
			continue
		}
		raw := props[p].data
		if len(raw) < 16 {
			return errors.New("geometry struct missing")
		}
		flags := le.Uint16(raw)
		uv := int(raw[2])
		if uv == 0 {
			if flags&128 != 0 {
				uv = 2
			} else if flags&4 != 0 {
				uv = 1
			}
		}
		if uv > 8 {
			return errors.New("too many UV channels")
		}
		at := 16
		if flags&8 != 0 {
			at += n * 4
		}
		at += n*uv*8 + int(le.Uint32(raw[4:]))*8
		if at < 0 || at+24 > len(raw) {
			return errors.New("truncated morph target")
		}
		morphHeader := at
		hasVertices := le.Uint32(raw[at+16:]) != 0
		hasNormals := le.Uint32(raw[at+20:]) != 0
		at += 24
		if !hasVertices || at+n*12 > len(raw) || (hasNormals && at+n*24 > len(raw)) {
			return errors.New("truncated vertex data")
		}
		ix := 4 + int(skin.data[1])
		weights := ix + n*4
		for v := 0; v < n; v++ {
			position := readPedVector(raw[at+v*12:])
			normal := pedVector{}
			if hasNormals {
				normal = readPedVector(raw[at+n*12+v*12:])
			}
			result := pedVector{}
			resultNormal := pedVector{}
			for j := 0; j < 4; j++ {
				w := float64(math.Float32frombits(le.Uint32(skin.data[weights+(v*4+j)*4:])))
				if w == 0 {
					continue
				}
				id, ok := reverse[skin.data[ix+v*4+j]]
				if !ok {
					return errors.New("unknown weighted bone")
				}
				s, ok := source[id]
				if !ok {
					return errors.New("source bone missing")
				}
				t, ok := target[id]
				if !ok {
					return errors.New("target bone missing")
				}
				local := position.sub(s)
				rotNormal := normal
				if child, ok := next[id]; ok {
					se, sa := source[child]
					te, ta := target[child]
					if sa && ta {
						a, b := se.sub(s), te.sub(t)
						la, lb := a.length(), b.length()
						if la > .01 && lb > .01 {
							ratio := lb / la
							if ratio < .4 || ratio > 2.5 {
								return errors.New("incompatible original ped proportions")
							}
							unit := a.mul(1 / la)
							local = local.add(unit.mul(local.dot(unit) * (ratio - 1)))
							local = rotatePedVector(local, a, b)
							rotNormal = rotatePedVector(normal, a, b)
						}
					}
				}
				result = result.add(t.add(local).mul(w))
				resultNormal = resultNormal.add(rotNormal.mul(w))
			}
			for _, component := range result {
				if math.IsNaN(component) || math.IsInf(component, 0) || math.Abs(component) > 5 {
					return errors.New("invalid retargeted vertex")
				}
			}
			writePedVector(raw[at+v*12:], result)
			if hasNormals {
				length := resultNormal.length()
				if length > .001 {
					resultNormal = resultNormal.mul(1 / length)
				}
				writePedVector(raw[at+n*12+v*12:], resultNormal)
			}
		}
		// The GTA skeleton can change the model's bounds relative to the
		// authored rest pose. Keep the culling sphere around the bound mesh.
		lower := readPedVector(raw[at:])
		upper := lower
		for v := 1; v < n; v++ {
			point := readPedVector(raw[at+v*12:])
			for axis, coordinate := range point {
				lower[axis] = min(lower[axis], coordinate)
				upper[axis] = max(upper[axis], coordinate)
			}
		}
		center := lower.add(upper).mul(.5)
		radius := 0.0
		for v := 0; v < n; v++ {
			point := readPedVector(raw[at+v*12:])
			radius = max(radius, point.sub(center).length())
		}
		writePedVector(raw[morphHeader:], center)
		le.PutUint32(raw[morphHeader+12:], math.Float32bits(float32(radius+0.0001)))
	}
	return nil
}
