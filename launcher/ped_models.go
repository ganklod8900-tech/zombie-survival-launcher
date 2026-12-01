package main

// RenderWare skin rebinding keeps animation frames and inverse bind matrices
// from the player's own game. No original GTA mesh is included in this project.
import (
	"encoding/binary"
	"errors"
	"fmt"
	"math"
)

type rwPart struct {
	kind, version uint32
	data          []byte
}

var le = binary.LittleEndian

func rwParts(raw []byte) ([]rwPart, error) {
	var parts []rwPart
	for len(raw) > 0 {
		if len(raw) < 12 {
			return nil, errors.New("truncated RenderWare header")
		}
		size := int(le.Uint32(raw[4:8]))
		if size < 0 || size > len(raw)-12 {
			return nil, errors.New("invalid RenderWare size")
		}
		parts = append(parts, rwPart{le.Uint32(raw), le.Uint32(raw[8:12]), append([]byte(nil), raw[12:12+size]...)})
		raw = raw[12+size:]
		if len(parts) > 4096 {
			return nil, errors.New("too many RenderWare chunks")
		}
	}
	return parts, nil
}
func rwEncode(parts ...rwPart) []byte {
	var raw []byte
	for _, p := range parts {
		h := make([]byte, 12)
		le.PutUint32(h, p.kind)
		le.PutUint32(h[4:], uint32(len(p.data)))
		le.PutUint32(h[8:], p.version)
		raw = append(raw, h...)
		raw = append(raw, p.data...)
	}
	return raw
}
func rwFind(parts []rwPart, kind uint32) (rwPart, error) {
	for _, p := range parts {
		if p.kind == kind {
			return p, nil
		}
	}
	return rwPart{}, fmt.Errorf("RenderWare chunk %d missing", kind)
}
func pedClump(raw []byte) (rwPart, []rwPart, error) {
	if len(raw) < 12 || le.Uint32(raw) != 16 {
		return rwPart{}, nil, errors.New("ped clump missing")
	}
	size := int(le.Uint32(raw[4:]))
	if size < 0 || size > len(raw)-12 {
		return rwPart{}, nil, errors.New("truncated ped clump")
	}
	roots, e := rwParts(raw[:12+size])
	if e != nil {
		return rwPart{}, nil, e
	}
	parts, e := rwParts(roots[0].data)
	return roots[0], parts, e
}
func pedBones(parts []rwPart) (map[uint32]byte, error) {
	frame, e := rwFind(parts, 14)
	if e != nil {
		return nil, e
	}
	children, e := rwParts(frame.data)
	if e != nil {
		return nil, e
	}
	for _, child := range children {
		if child.kind != 3 {
			continue
		}
		plugins, e := rwParts(child.data)
		if e != nil {
			return nil, e
		}
		for _, p := range plugins {
			if p.kind != 286 || len(p.data) < 20 {
				continue
			}
			count := int(le.Uint32(p.data[8:]))
			if count < 1 || count > 255 || 20+count*12 > len(p.data) {
				continue
			}
			ids := map[uint32]byte{}
			seen := map[uint32]bool{}
			for i := 0; i < count; i++ {
				at := 20 + i*12
				id := le.Uint32(p.data[at:])
				index := le.Uint32(p.data[at+4:])
				if index >= uint32(count) || seen[index] {
					return nil, errors.New("invalid bone hierarchy")
				}
				seen[index] = true
				ids[id] = byte(index)
			}
			return ids, nil
		}
	}
	return nil, errors.New("ped animation hierarchy missing")
}
func pedGeometry(parts []rwPart) (rwPart, []rwPart, int, error) {
	list, e := rwFind(parts, 26)
	if e != nil {
		return rwPart{}, nil, 0, e
	}
	children, e := rwParts(list.data)
	if e != nil {
		return rwPart{}, nil, 0, e
	}
	header, e := rwFind(children, 1)
	if e != nil || len(header.data) < 4 || le.Uint32(header.data) != 1 {
		return rwPart{}, nil, 0, errors.New("only single-geometry SA peds are supported")
	}
	geom, e := rwFind(children, 15)
	if e != nil {
		return rwPart{}, nil, 0, e
	}
	props, e := rwParts(geom.data)
	if e != nil {
		return rwPart{}, nil, 0, e
	}
	st, e := rwFind(props, 1)
	if e != nil || len(st.data) < 16 || st.data[3] != 0 {
		return rwPart{}, nil, 0, errors.New("unsupported native ped geometry")
	}
	n := int(le.Uint32(st.data[8:]))
	if n < 1 || n > 65535 {
		return rwPart{}, nil, 0, errors.New("invalid vertex count")
	}
	return list, props, n, nil
}
func pedSkin(props []rwPart, n int) (rwPart, error) {
	ext, e := rwFind(props, 3)
	if e != nil {
		return rwPart{}, e
	}
	plugins, e := rwParts(ext.data)
	if e != nil {
		return rwPart{}, e
	}
	skin, e := rwFind(plugins, 278)
	if e != nil {
		return rwPart{}, e
	}
	if len(skin.data) < 4 {
		return rwPart{}, errors.New("truncated skin")
	}
	count, used := int(skin.data[0]), int(skin.data[1])
	needed := 4 + used + n*20 + count*64
	if count < 1 || count > 128 || used > count || len(skin.data) < needed+12 {
		return rwPart{}, errors.New("unsupported skin binding")
	}
	return skin, nil
}
func bindPedModel(original, authored []byte) ([]byte, error) {
	root, old, e := pedClump(original)
	if e != nil {
		return nil, e
	}
	_, fresh, e := pedClump(authored)
	if e != nil {
		return nil, e
	}
	oldIDs, e := pedBones(old)
	if e != nil {
		return nil, e
	}
	newIDs, e := pedBones(fresh)
	if e != nil {
		return nil, e
	}
	indexID := map[byte]uint32{}
	for id, index := range newIDs {
		indexID[index] = id
	}
	_, oldGeo, oldN, e := pedGeometry(old)
	if e != nil {
		return nil, e
	}
	oldSkin, e := pedSkin(oldGeo, oldN)
	if e != nil {
		return nil, e
	}
	list, newGeo, n, e := pedGeometry(fresh)
	if e != nil {
		return nil, e
	}
	skin, e := pedSkin(newGeo, n)
	if e != nil {
		return nil, e
	}
	if e = retargetPedGeometry(newGeo, skin, n, oldSkin, oldN, newIDs, oldIDs); e != nil {
		return nil, e
	}
	oldMatrixAt := 4 + int(oldSkin.data[1]) + oldN*20
	boneCount := int(oldSkin.data[0])
	matrices := oldSkin.data[oldMatrixAt : oldMatrixAt+boneCount*64]
	idxAt := 4 + int(skin.data[1])
	weightsAt := idxAt + n*4
	indices := make([]byte, n*4)
	used := map[byte]bool{}
	for v := 0; v < n; v++ {
		sum := float32(0)
		for j := 0; j < 4; j++ {
			at := v*4 + j
			weight := math.Float32frombits(le.Uint32(skin.data[weightsAt+at*4:]))
			if math.IsNaN(float64(weight)) || weight < 0 || weight > 1 {
				return nil, errors.New("invalid skin weight")
			}
			sum += weight
			if weight == 0 {
				continue
			}
			id, ok := indexID[skin.data[idxAt+at]]
			if !ok {
				return nil, errors.New("authored bone index missing")
			}
			index, ok := oldIDs[id]
			if !ok || int(index) >= boneCount {
				return nil, fmt.Errorf("original model lacks required bone %d", id)
			}
			indices[at] = index
			used[index] = true
		}
		if sum < .99 || sum > 1.01 {
			return nil, errors.New("skin weights do not sum to one")
		}
	}
	bound := []byte{byte(boneCount), byte(len(used)), 4, 0}
	for i := 0; i < boneCount; i++ {
		if used[byte(i)] {
			bound = append(bound, byte(i))
		}
	}
	bound = append(bound, indices...)
	bound = append(bound, skin.data[weightsAt:weightsAt+n*16]...)
	bound = append(bound, matrices...)
	bound = append(bound, make([]byte, 12)...)
	for i, p := range newGeo {
		if p.kind == 3 {
			plugins, _ := rwParts(p.data)
			for j := range plugins {
				if plugins[j].kind == 278 {
					plugins[j].data = bound
				}
			}
			newGeo[i].data = rwEncode(plugins...)
		}
	}
	listParts, _ := rwParts(list.data)
	for i := range listParts {
		if listParts[i].kind == 15 {
			listParts[i].data = rwEncode(newGeo...)
		}
	}
	list.data = rwEncode(listParts...)
	atomicCount := 0
	for i := range old {
		switch old[i].kind {
		case 26:
			old[i] = list
		case 20:
			atomicCount++
		}
	}
	if atomicCount != 1 {
		return nil, errors.New("unsupported multi-atomic ped")
	}
	root.data = rwEncode(old...)
	return rwEncode(root), nil
}
