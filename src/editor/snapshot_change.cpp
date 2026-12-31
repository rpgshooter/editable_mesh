#include "snapshot_change.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/variant.hpp>

#include <algorithm>

using namespace godot;

namespace em {

namespace {

constexpr int64_t CHUNK = 64;

template <typename T>
bool same(const T &p_first, int64_t p_first_start, const T &p_second, int64_t p_second_start, int64_t p_count) {
	return std::equal(p_first.ptr() + p_first_start, p_first.ptr() + p_first_start + p_count, p_second.ptr() + p_second_start);
}

template <typename T>
Dictionary array_change(const T &p_before, const T &p_after) {
	const int64_t before_size = p_before.size();
	const int64_t after_size = p_after.size();
	const int64_t shorter = std::min(before_size, after_size);

	int64_t head = 0;
	while (head < shorter && same(p_before, head, p_after, head, 1)) {
		head++;
	}
	if (head == before_size && head == after_size) {
		return Dictionary();
	}
	int64_t tail = 0;
	while (tail < shorter - head && same(p_before, before_size - tail - 1, p_after, after_size - tail - 1, 1)) {
		tail++;
	}
	PackedInt32Array chunks;
	int64_t chunked = 0;
	for (int64_t start = 0; start < shorter; start += CHUNK) {
		const int64_t count = std::min(CHUNK, shorter - start);
		if (!same(p_before, start, p_after, start, count)) {
			chunks.push_back(int32_t(start / CHUNK));
			chunked += count;
		}
	}

	Dictionary change;
	const int64_t chunk_cost = chunked * 2 + before_size + after_size - shorter * 2 + chunks.size();
	if (chunk_cost >= before_size + after_size - (head + tail) * 2) {
		change["start"] = head;
		change["tail"] = tail;
		change["before"] = p_before.slice(head, before_size - tail);
		change["after"] = p_after.slice(head, after_size - tail);
		return change;
	}
	T before;
	T after;
	for (int64_t i = 0; i < chunks.size(); i++) {
		const int64_t start = int64_t(chunks[i]) * CHUNK;
		const int64_t end = std::min(start + CHUNK, shorter);
		before.append_array(p_before.slice(start, end));
		after.append_array(p_after.slice(start, end));
	}
	before.append_array(p_before.slice(shorter, before_size));
	after.append_array(p_after.slice(shorter, after_size));
	change["shared"] = shorter;
	change["chunks"] = chunks;
	change["before"] = before;
	change["after"] = after;
	return change;
}

template <typename T>
bool apply_array(Dictionary &r_snapshot, const Variant &p_key, const Dictionary &p_change, bool p_forward) {
	T array = r_snapshot.get(p_key, T());
	const T from = p_change[p_forward ? "before" : "after"];
	const T to = p_change[p_forward ? "after" : "before"];
	if (p_change.has("chunks")) {
		const PackedInt32Array chunks = p_change["chunks"];
		const int64_t shared = p_change["shared"];
		int64_t read = 0;
		for (int64_t i = 0; i < chunks.size(); i++) {
			const int64_t start = int64_t(chunks[i]) * CHUNK;
			const int64_t count = std::min(CHUNK, shared - start);
			if (start + count > array.size() || !same(array, start, from, read, count)) {
				return false;
			}
			std::copy(to.ptr() + read, to.ptr() + read + count, array.ptrw() + start);
			read += count;
		}
		const int64_t rest = from.size() - read;
		if (array.size() != shared + rest || !same(array, shared, from, read, rest)) {
			return false;
		}
		array.resize(shared);
		array.append_array(to.slice(read, to.size()));
	} else {
		const int64_t start = p_change["start"];
		const int64_t tail = p_change["tail"];
		if (array.size() != start + from.size() + tail || !same(array, start, from, 0, from.size())) {
			return false;
		}
		T next = array.slice(0, start);
		next.append_array(to);
		next.append_array(array.slice(array.size() - tail, array.size()));
		array = next;
	}
	r_snapshot[p_key] = array;
	return true;
}

} // namespace

Dictionary make_change(const Dictionary &p_before, const Dictionary &p_after) {
	Dictionary change;
	Array keys = p_before.keys();
	const Array after_keys = p_after.keys();
	for (int64_t i = 0; i < after_keys.size(); i++) {
		if (!p_before.has(after_keys[i])) {
			keys.append(after_keys[i]);
		}
	}
	for (int64_t i = 0; i < keys.size(); i++) {
		const Variant key = keys[i];
		const Variant before = p_before.get(key, Variant());
		const Variant after = p_after.get(key, Variant());
		Dictionary part;
		switch (before.get_type() == Variant::NIL ? after.get_type() : before.get_type()) {
			case Variant::PACKED_VECTOR3_ARRAY:
				part = array_change<PackedVector3Array>(before, after);
				break;
			case Variant::PACKED_INT32_ARRAY:
				part = array_change<PackedInt32Array>(before, after);
				break;
			default:
				part = array_change<PackedFloat32Array>(before, after);
				break;
		}
		if (!part.is_empty()) {
			change[key] = part;
		}
	}
	return change;
}

bool apply_change(Dictionary &r_snapshot, const Dictionary &p_change, bool p_forward) {
	Dictionary next = r_snapshot.duplicate();
	const Array keys = p_change.keys();
	for (int64_t i = 0; i < keys.size(); i++) {
		const Dictionary part = p_change[keys[i]];
		bool applied = false;
		switch (Variant(part["before"]).get_type()) {
			case Variant::PACKED_VECTOR3_ARRAY:
				applied = apply_array<PackedVector3Array>(next, keys[i], part, p_forward);
				break;
			case Variant::PACKED_INT32_ARRAY:
				applied = apply_array<PackedInt32Array>(next, keys[i], part, p_forward);
				break;
			default:
				applied = apply_array<PackedFloat32Array>(next, keys[i], part, p_forward);
				break;
		}
		if (!applied) {
			return false;
		}
	}
	r_snapshot = next;
	return true;
}

} // namespace em
