/**
 * slang - a simple scripting language.
 *
 * garbage collector.
 *
 * \author Felix Lubbe
 * \copyright Copyright (c) 2026
 * \license Distributed under the MIT software license (see accompanying LICENSE.txt).
 */

#include <algorithm>
#include <format>
#include <cstring>
#include <utility>

#include "vector.h"
#include "gc.h"

#ifdef GC_DEBUG
#    include <print>
#    define GC_LOG(...) std::println(stderr, "GC: {}", std::format(__VA_ARGS__))
#else
#    define GC_LOG(...)
#endif

namespace si = slang::interpreter;

namespace slang::gc
{

/**
 * Load a pointer from an address, given by `base` and `offset`.
 *
 * @note There are no alignment requirements on the pointer.
 *
 * @param base The base address.
 * @param offset Offset from the base.
 * @returns Returns the loaded pointer.
 */
static inline void* load_pointer(
  const void* base,
  std::size_t offset) noexcept
{
    void* p;
    std::memcpy(
      static_cast<void*>(&p),
      static_cast<const std::byte*>(base) + offset,    // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)
      sizeof(void*));
    return p;
}

void garbage_collector::mark_object(
  void* obj)
{
    if(obj == nullptr)
    {
        GC_LOG("mark_object: null object passed in");

        // nothing to mark.
        return;
    }

    auto it = objects.find(obj);
    if(it == objects.end())
    {
        auto it = persistent_objects.find(obj);
        if(it == persistent_objects.end())
        {
            GC_LOG("mark_object: object {} not part of GC set", obj);

            // nothing to mark.
            return;
        }

        if(it->second.reference_count == 0)
        {
            GC_LOG("mark_object {}\n", obj);
            throw gc_error("Cannot mark object: Reference count is zero.");
        }

        if(it->second.layout == nullptr)
        {
            GC_LOG("mark_object {}\n", obj);
            throw gc_error("Cannot mark object: Missing layout information.");
        }

        GC_LOG("mark_object {}: object layout", obj);
        void* outer_obj = load_pointer(obj, 0);
        for(auto offset: *it->second.layout)
        {
            auto* inner_obj = load_pointer(outer_obj, offset);
            mark_object(inner_obj);
        }

        return;
    }

    gc_object& obj_info = it->second;
    if((obj_info.flags & gc_object::of_reachable) != 0)
    {
        GC_LOG("mark_object: object {} already marked", obj);

        return;
    }

    GC_LOG("mark_object {}", obj);
    obj_info.flags |= gc_object::of_reachable;

    if(obj_info.type == gc_object_type::array_str
       || obj_info.type == gc_object_type::array_aref)
    {
        auto* array = static_cast<si::fixed_vector<void*>*>(obj_info.addr);
        for(void*& ref: *array)
        {
            mark_object(ref);
        }
    }
    else if(obj_info.type == gc_object_type::obj)
    {
        if(!obj_info.layout_id.has_value())
        {
            throw gc_error("Cannot mark object: Missing layout information.");
        }

        GC_LOG("mark_object: object layout");
        const auto& layout = type_layouts[obj_info.layout_id.value()];
        for(auto offset: layout.second)
        {
            auto* inner_obj = load_pointer(obj_info.addr, offset);
            mark_object(inner_obj);
        }
    }
}

/**
 * Delete an object and track the allocated bytes.
 *
 * @tparam T The object type.
 * @param obj The object to delete.
 * @param size The object's size.
 * @param allocated_bytes The currently allocated bytes to by updated after the deletion.
 * @throws Throws a `gc_error` if the object size is larger than `allocated_bytes`.
 */
template<typename T>
void object_deleter(
  gsl::owner<void*> obj,
  std::size_t obj_byte_size,
  std::size_t& allocated_bytes)
{
    delete static_cast<T*>(obj);

    if(obj_byte_size > allocated_bytes)
    {
        throw gc_error(
          std::format(
            "Inconsistent allocation stats: obj_byte_size ({}) > allocated_bytes({}).",
            obj_byte_size,
            allocated_bytes));
    }
    allocated_bytes -= obj_byte_size;
}

void garbage_collector::delete_object(
  const gc_object& obj_info)
{
    GC_LOG("delete_object {} (type {})", obj_info.addr, to_string(obj_info.type));

    if(obj_info.type == gc_object_type::str)
    {
        object_deleter<std::string>(
          obj_info.addr,
          obj_info.size,
          allocated_bytes);
    }
    else if(obj_info.type == gc_object_type::obj)
    {
        ::operator delete(obj_info.addr, std::align_val_t{obj_info.alignment});

        if(obj_info.size > allocated_bytes)
        {
            throw gc_error("Inconsistent allocation stats: obj_info.size > allocated_bytes");
        }
        allocated_bytes -= obj_info.size;
    }
    else if(obj_info.type == gc_object_type::array_i8)
    {
        object_deleter<si::fixed_vector<std::int8_t>>(
          obj_info.addr,
          obj_info.size,
          allocated_bytes);
    }
    else if(obj_info.type == gc_object_type::array_i16)
    {
        object_deleter<si::fixed_vector<std::int16_t>>(
          obj_info.addr,
          obj_info.size,
          allocated_bytes);
    }
    else if(obj_info.type == gc_object_type::array_i32)
    {
        object_deleter<si::fixed_vector<std::int32_t>>(
          obj_info.addr,
          obj_info.size,
          allocated_bytes);
    }
    else if(obj_info.type == gc_object_type::array_i64)
    {
        object_deleter<si::fixed_vector<std::int64_t>>(
          obj_info.addr,
          obj_info.size,
          allocated_bytes);
    }
    else if(obj_info.type == gc_object_type::array_f32)
    {
        object_deleter<si::fixed_vector<float>>(
          obj_info.addr,
          obj_info.size,
          allocated_bytes);
    }
    else if(obj_info.type == gc_object_type::array_f64)
    {
        object_deleter<si::fixed_vector<double>>(
          obj_info.addr,
          obj_info.size,
          allocated_bytes);
    }
    else if(obj_info.type == gc_object_type::array_str)
    {
        object_deleter<si::fixed_vector<std::string*>>(
          obj_info.addr,
          obj_info.size,
          allocated_bytes);
    }
    else if(obj_info.type == gc_object_type::array_aref)
    {
        object_deleter<si::fixed_vector<void*>>(
          obj_info.addr,
          obj_info.size,
          allocated_bytes);
    }
    else
    {
        throw gc_error(
          std::format(
            "Invalid type '{}' for GC array.",
            std::to_underlying(obj_info.type)));
    }
}

void* garbage_collector::add_root(
  void* obj)
{
    GC_LOG("add root {}", obj);

    if(obj == nullptr)
    {
        throw gc_error("Cannot add nullptr to root set.");
    }

    auto it = root_set.find(obj);
    if(it == root_set.end())
    {
        root_set.insert({obj, 1});
    }
    else
    {
        ++it->second;
    }

    return obj;
}

void garbage_collector::remove_root(
  void* obj)
{
    GC_LOG("remove_root {}", obj);

    auto it = root_set.find(obj);
    if(it == root_set.end())
    {
        throw gc_error(
          std::format(
            "Cannot remove root for object at {}, since it does not exist in the GC root set.",
            obj));
    }

    if(it->second == 0)
    {
        throw gc_error(
          std::format(
            "Negative reference count for GC root {}",
            obj));
    }
    --it->second;

    GC_LOG("            ref_count {}", it->second);

    if(it->second == 0)
    {
        root_set.erase(it);
    }
}

void garbage_collector::run()
{
    GC_LOG("------- run -------");

    gc_run_requested = false;
    ++gc_run_count;

    std::size_t object_set_size = objects.size();

    // collect roots.
    std::set<void*> current_root_set;
    for(auto& [obj, ref_count]: root_set)
    {
        current_root_set.insert(obj);
    }
    for(auto& [obj, props]: persistent_objects)
    {
        current_root_set.insert(obj);
    }
    for(auto& [obj, ref_count]: temporary_objects)
    {
        current_root_set.insert(obj);
    }

    // mark objects.
    for(void* obj: current_root_set)
    {
        mark_object(obj);
    }

    // free unreachable objects.
    for(auto& [obj, obj_info]: objects)
    {
        if((obj_info.flags & gc_object::of_reachable) != 0)
        {
            continue;
        }

        GC_LOG("collecting {}", obj);
        delete_object(obj_info);
    }

    for(auto it = objects.begin(); it != objects.end();)
    {
        if((it->second.flags & gc_object::of_reachable) == 0)
        {
            it = objects.erase(it);
        }
        else
        {
            ++it;
        }
    }

    for(auto& [obj, obj_info]: objects)
    {
        obj_info.flags &= ~gc_object::of_reachable;
    }

    if(object_set_size < objects.size())
    {
        throw gc_error(
          std::format(
            "Object list grew during GC run: {} -> {}",
            object_set_size,
            objects.size()));
    }

    // set threshold for next run
    gc_run_threshold_bytes = std::max(
      gc_run_min_thresold_bytes,
      static_cast<std::size_t>(allocated_bytes * gc_run_growth_factor));
    allocated_bytes_since_gc = 0;

#ifdef GC_DEBUG
    GC_LOG("run: {} -> {}, {} bytes allocated", object_set_size, objects.size(), allocated_bytes);
    GC_LOG("----- objects -----");
    for(auto& [obj, obj_info]: objects)
    {
        GC_LOG("     obj {}, type {}, flags {}", obj, to_string(obj_info.type), obj_info.flags);
    }
    GC_LOG("------ roots ------");
    for(auto& [obj, ref_count]: root_set)
    {
        GC_LOG("     obj {}, ref_count {}", obj, ref_count);
    }
    GC_LOG("--- temporaries ---");
    for(auto& [obj, ref_count]: temporary_objects)
    {
        GC_LOG("     obj {}, ref_count {}", obj, ref_count);
    }
    GC_LOG("-------------------");
#endif
}

void garbage_collector::reset()
{
#ifdef GC_DEBUG
    std::size_t object_count = objects.size();
#endif

    root_set.clear();
    temporary_objects.clear();

    for(auto& [obj, obj_info]: objects)
    {
        delete_object(obj_info);
    }
    objects.clear();

    GC_LOG("reset {} -> 0", object_count);

#ifdef GC_DEBUG
    if(allocated_bytes > 0)
    {
        GC_LOG("allocated bytes after reset: {}", allocated_bytes);
    }
#endif

    allocated_bytes = 0;
    allocated_bytes_since_gc = 0;
    gc_run_threshold_bytes = 0;
}

void* garbage_collector::add_persistent(
  void* obj,
  std::size_t layout_id)
{
    GC_LOG("add_persistent {} (layout id {})", obj, layout_id);

    if(obj == nullptr)
    {
        throw gc_error("Cannot add null object to persistent set.");
    }

    auto layout_it = type_layouts.find(layout_id);
    if(layout_it == type_layouts.end())
    {
        throw gc_error(
          std::format(
            "No type for layout id {} registered.",
            layout_id));
    }

    auto it = persistent_objects.find(obj);
    if(it == persistent_objects.end())
    {
        persistent_objects.insert(
          {obj,
           gc_persistent_object{
             .layout = &layout_it->second.second,
             .reference_count = 1}});
    }
    else
    {
        ++persistent_objects[obj].reference_count;
    }

    return obj;
}

void garbage_collector::remove_persistent(
  void* obj)
{
    GC_LOG("remove_persistent {}", obj);

    auto it = persistent_objects.find(obj);
    if(it == persistent_objects.end())
    {
        throw gc_error(
          std::format(
            "Reference at {} does not exist in GC persistent object set.",
            obj));
    }

    --it->second.reference_count;
    if(it->second.reference_count == 0)
    {
        persistent_objects.erase(it);
    }
}

void* garbage_collector::add_temporary(
  void* obj)
{
    GC_LOG("add_temporary {}", obj);

    if(obj == nullptr)
    {
        return nullptr;
    }

    auto it = temporary_objects.find(obj);
    if(it == temporary_objects.end())
    {
        temporary_objects.insert({obj, 1});
    }
    else
    {
        ++it->second;
    }

    return obj;
}

void garbage_collector::remove_temporary(
  void* obj)
{
    GC_LOG("remove_temporary {}", obj);

    if(obj == nullptr)
    {
        return;
    }

    auto it = temporary_objects.find(obj);
    if(it == temporary_objects.end())
    {
        throw gc_error(
          std::format(
            "Reference at {} does not exist in GC temporary object set.",
            obj));
    }

    if(it->second == 0)
    {
        throw gc_error(
          std::format(
            "Temporary at {} has no references.",
            obj));
    }

    --it->second;
    if(it->second == 0)
    {
        temporary_objects.erase(it);
    }
}

gc_object_type garbage_collector::get_object_type(
  void* obj) const
{
    GC_LOG("get_object_type {}", obj);

    auto it = objects.find(obj);
    if(it == objects.end())
    {
        throw gc_error(
          std::format(
            "Reference at {} does not exist in the GC object list.",
            obj));
    }

    return it->second.type;
}

std::size_t garbage_collector::register_type_layout(
  std::string name,
  std::vector<std::size_t> layout)
{
    // check if the layout already exists
    auto it = std::ranges::find_if(
      std::as_const(type_layouts),
      [&name](const std::pair<std::size_t, std::pair<std::string, std::vector<size_t>>>& t) -> bool
      {
          return t.second.first == name;
      });
    if(it != type_layouts.cend())
    {
        throw gc_error(
          std::format(
            "Layout for type '{}' already registered.",
            name));
    }

    // find the first free identifier.
    std::size_t id = 0;
    for(; id < type_layouts.size(); ++id)
    {
        if(!type_layouts.contains(id))
        {
            break;
        }
    }

    type_layouts.insert(
      {id,
       std::make_pair(
         std::move(name),
         std::move(layout))});
    return id;
}

std::size_t garbage_collector::check_type_layout(
  const std::string& name,
  const std::vector<std::size_t>& layout) const
{
    // check if the layout already exists
    auto it = std::ranges::find_if(
      std::as_const(type_layouts),
      [&name](const std::pair<std::size_t, std::pair<std::string, std::vector<size_t>>>& t) -> bool
      {
          return t.second.first == name;
      });
    if(it == type_layouts.cend())
    {
        throw gc_error(
          std::format(
            "Layout for type '{}' not found.",
            name));
    }

    if(it->second.second != layout)
    {
        throw gc_error(
          std::format(
            "A different layout was already registered for type '{}'.",
            name));
    }

    return it->first;
}

std::size_t garbage_collector::get_type_layout_id(
  const std::string& name) const
{
    auto it = std::ranges::find_if(
      std::as_const(type_layouts),
      [name](const std::pair<std::size_t, std::pair<std::string, std::vector<std::size_t>>>& layout) -> bool
      {
          return layout.second.first == name;
      });
    if(it == type_layouts.cend())
    {
        throw gc_error(
          std::format(
            "No type layout for type '{}' registered.",
            name));
    }

    return it->first;
}

std::size_t garbage_collector::get_type_layout_id(
  void* obj) const
{
    auto obj_it = objects.find(obj);
    if(obj_it == objects.end())
    {
        throw gc_error(
          std::format(
            "Reference at {} does not exist in the GC object list.",
            obj));
    }

    if(!obj_it->second.layout_id.has_value())
    {
        throw gc_error(
          std::format(
            "Object {} has no type layout.",
            obj));
    }

    return obj_it->second.layout_id.value();
}

std::string garbage_collector::layout_to_string(
  std::size_t layout_id) const
{
    for(const auto& it: type_layouts)
    {
        if(it.first == layout_id)
        {
            return it.second.first;
        }
    }

    throw gc_error(
      std::format(
        "No type layout for id {} registered.",
        layout_id));
}

}    // namespace slang::gc
