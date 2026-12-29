# Rainy annotation extension

This is a prototype migration candidate, independent of Crazy's IoC and Web.
Both backends use the same typed descriptor vocabulary in
`rainy/core/annotations/descriptor.hpp`, with one open, explicit annotation contract.

## Preferred: self-contained annotation type

    using namespace rainy::annotations;
    struct context { int checked{}; };
    struct required : annotation<annotation_target::parameter> {
        template <typename Param>
        void prepare(annotation_context& ctx) const {
            ++ctx.as<context>().checked;
        }
        template <typename Param>
        void execute(annotation_context& ctx) const {
            // Use Param, ctx.index and application-specific context.
        }
    };

The base declares static target, repeatable (default false), and
metadata_only (default false). These can instead be declared directly on
the annotation type, which is convenient for aggregate values with fields.
Targets support function, parameter and type, with bitwise | to combine them. both remains an alias for function | parameter. Method-level processing
uses Param = void. Type-dependent behavior can be constrained using
ordinary C++20 requires expressions on the member templates. At least
one prepare/execute stage must exist for the actual parameter type unless
the annotation explicitly declares metadata_only, for example:

    struct note {
        static constexpr auto target = annotation_target::both;
        static constexpr bool repeatable = true, metadata_only = true;
        char text[16];
    };

annotation_type<A> recognizes the declared contract, and
annotation_for<A, Param> checks the target and presence of behavior
(or explicit metadata-only status). The compiler verifies signatures
using C++20 concepts. Actual name/index resolution and duplicate checks
occur during registration or native scan, before invoking any consumer or
route-registration hook. Two annotations of the same non-repeatable type
on the same target are invalid, even when parameter selectors use
different name/index spellings. True repeatable annotations are retained
individually; query helpers return the first value.

The application supplies the actual context object. annotation_context
exposes its borrowed data, selected parameter index and as<State>().
The caller must supply the correct State type and lifetime. The application
decides when to execute the stages; member behavior is called on the const
stored annotation value and must put mutable state in the context.

## External annotations and adapters

An independent library can describe a pre-existing type via the public
annotation_traits<A> and provide its behavior via
anno_processor<A, Param> without modifying the parser:

    template <typename T> struct bounds { T minimum; T maximum; };

    template <typename T>
    struct rainy::annotations::annotation_traits<bounds<T>>
        : rainy::annotations::annotation<
              rainy::annotations::annotation_target::parameter> {};

    template <>
    struct rainy::annotations::anno_processor<bounds<int>, int> {
        void prepare(const bounds<int>& value, rainy::annotations::annotation_context& ctx);
        void execute(const bounds<int>& value, rainy::annotations::annotation_context& ctx);
    };

Define traits/processor specializations before the annotated definition is
registered/scanned. Member-template behavior takes precedence over the
external adapter for each stage. Legacy external processors receiving a
void* context are compatible. The typed bounds<int> processor cannot
silently process a double parameter; that use is rejected. Unknown
annotation values or semantic annotations without matching behavior are
also rejected. Only explicitly metadata-only values have null thunks.

Invalid C++20 programmatic add/add_grouped returns false; the required
annotation macros instead throw a Rainy logic_error on invalid registration
during static initialization, so an invalid declaration cannot quietly
disappear. Native scan returns false and does not call the visitor.
The shared external tests exercise target, wrong argument type, missing
behavior, undeclared contract, duplicate rejection and repeatable success.

The C++20 registry owns copies of annotation values in Rainy's typed shared
storage. Type-mismatched queries return nullptr. Bindings borrow those
stable payload addresses and must not outlive their metadata. Native
bindings borrow static constexpr reflected annotation values. C++26
requires literal structural values; C++20 can own runtime values such as
a Rainy string, as verified in the independent consumer test.

## C++20 (Rainy member traits + explicit names)

```cpp
using namespace rainy::annotations;
class controller {
public:
    RAINY_ANNOTATE_MEMBER(&controller::handler, parameter_names("page", "count"),
        route_marker("/hello"),
        parameter("page", required{}),
        parameter(1, default_value{1}))
    void handler(int page, int count);
};
```

The annotation macro does not generate or rewrite the method declaration.
Its registration function and inline static storage live in a named nested
type, not in data or function members of the annotated host. The host gains
no vtable, object storage, or change in aggregate/standard-layout properties.
C++26 reflection of all declarations may still see the nested type; it is
not a data member or member function. The native annotation syntax is unchanged.
An address ODR-use in a static assertion retains registration for instantiated
class-template specializations without requiring a host instance.
`parameter_names()` can be omitted for index-only or function-level annotations;
otherwise explicitly list all function parameter names. The registry rejects a
group with a nonexistent target, duplicate names, or an invalid index.
Metadata owns annotation values with Rainy's typed shared pointers. It retains
Rainy's function signature and parameter type information and produces shared
`processor_binding` thunks. Use `get_parameter_annotation<T>(index)` to read
parameter-specific values. The original ungrouped `RAINY_ANNOTATE_MEMBER`
also accepts multiple parameter annotations and legacy grouped descriptors. Both backends normalize through visit_annotation.

## Class/type annotations

A distinct type target supports arbitrary typed metadata and behavior:

    struct service_scope {
        static constexpr auto target = annotation_target::type;
        static constexpr bool repeatable = false, metadata_only = false;
        int id;
        template <typename Owner>
        void execute(annotation_context& context) const;
    };

C++20 uses the reusable in-class decoration macro:

    class service {
        RAINY_ANNOTATE_TYPE(service, service_scope{31})
    };

Declare one macro per type, anywhere in its class body (public/private is
fine); multiple arbitrary annotation values can be passed to that macro.
It registers through the same named nested type marker as the member macro;
no virtual function or direct data member is added to the host. Reading
runtime_type_registry::instance().find<service>() exposes independent
class metadata, typed values and typed processor bindings. Unlike member
annotations this registry does not contain method or parameter metadata.

GCC C++26 native class syntax:

    class [[= service_scope{31}]] service {};

Use native::scan_type<^^service>(visitor) to discover it. Both backends
validate type_annotation_for<Annotation, Owner>, invoke typed behaviors
with Owner as their template parameter and a distinct type_target_index
context, and reject mismatched targets and non-repeatable duplicates before
exposing metadata. A type annotation is registered independently of a function or
parameter annotation. The annotation value remains structural for native
attributes; native discovery does not enumerate every class by itself.

## C++26 (GCC native reflection)

```cpp
using namespace rainy::annotations;
[[= route_marker("/hello")]]
[[= parameter("page", required{})]]
[[= parameter("count", default_value{1})]]
void handler(int page, int count) {}
```

`native::scan<^^handler>(visitor)` enumerates real annotation and parameter
reflections, extracts typed structural descriptor values and emits
`processor_binding` records to the visitor. It obtains source parameter names
from the compiler. `native::parameter_reflections<^^handler>()` and
`native::return_type_reflection<^^handler>()` provide native signature metadata.
The native backend's reflected annotation objects must be structural literal
types; ordinary runtime-owned Rainy objects are allowed in the C++20 adapter
but cannot automatically become C++26 native annotations.

The common descriptor is a small structural language-level aggregate pack
rather than a dynamically allocated tuple: reflection requires literal
structural values. It has no standard-library dependency or Rainy ABI
dependency. Only the native adapter uses `<meta>` and compiler-required
`std::meta` / `std::define_static_array` facilities. The C++20 registry uses
Rainy's actual core containers, ownership, typeinfo, traits and utility.

The C++26 native backend does not enumerate all application controllers by
itself. Its generic visitor can feed a Web consumer, but the existing Crazy
application currently uses the C++20 backend and MSVC; full GCC Web/IoC
integration is a future milestone.

### Verify the native backend independently

GCC 16.1 tested with `-std=c++26 -freflection` on Windows; the same independent
target can be built using a compatible GCC compiler on Linux:

```sh
cmake -S extensions/rainy-toolkit/annotations/native -B build/native-annotations -G Ninja -DCMAKE_CXX_COMPILER=g++
cmake --build build/native-annotations
ctest --test-dir build/native-annotations --output-on-failure
```

Or compile directly (from Crazy's root):

```sh
g++ -std=c++26 -freflection -I extensions/rainy-toolkit/annotations/include extensions/rainy-toolkit/annotations/tests/native_reflection.cpp -o native_annotation_test
./native_annotation_test
```

The MSVC test remains `rainy.runtime_annotations` in Crazy's existing CTest
suite. Both tests exercise typed processors and invalid names, not just
metadata extraction.
