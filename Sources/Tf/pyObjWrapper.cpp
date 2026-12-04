//
// Copyright 2016 Pixar
//
// Licensed under the terms set forth in the LICENSE.txt file available at
// https://openusd.org/license.
//

#include "pxr/pxrns.h"

#include "Tf/pyObjWrapper.h"

#if PXR_PYTHON_SUPPORT_ENABLED
#include "Tf/pyLock.h"
#include "Tf/pyUtils.h"
#include "Tf/type.h"

#include "pxr/external/boost/python/converter/registry.hpp"
#include "pxr/external/boost/python/converter/registrations.hpp"
#include "pxr/external/boost/python/handle.hpp"
#include "pxr/external/boost/python/object.hpp"
#include "pxr/external/boost/python/type_id.hpp"

#include <string>

PXR_NAMESPACE_OPEN_SCOPE

TF_REGISTRY_FUNCTION(TfType)
{
    TfType::Define<TfPyObjWrapper>();
}

namespace {

// A custom deleter for shared_ptr<pxr_boost::python::object> that takes the
// python lock before deleting the python object.  This is necessary since it's
// invalid to decrement the python refcount without holding the lock.
struct _DeleteObjectWithLock {
    void operator()(pxr_boost::python::object *obj) const {
        PXR_NS::TfPyLock lock;
        delete obj;
    }
};
}

TfPyObjWrapper::TfPyObjWrapper()
{
    TfPyLock lock;
    TfPyObjWrapper none((pxr_boost::python::object())); // <- extra parens for "most
                                                    // vexing parse".
    *this = none;
}

TfPyObjWrapper::TfPyObjWrapper(pxr_boost::python::object obj)
    : _objectPtr(new object(obj), _DeleteObjectWithLock())
{
}

PyObject *
TfPyObjWrapper::ptr() const
{
    return _objectPtr->ptr();
}

bool
TfPyObjWrapper::operator==(TfPyObjWrapper const &other) const
{
    // If they point to the exact same object instance, we know they're equal.
    if (_objectPtr == other._objectPtr)
        return true;

    // Otherwise lock and let python determine equality.
    TfPyLock lock;
    return Get() == other.Get();
}

bool
TfPyObjWrapper::operator!=(TfPyObjWrapper const &other) const
{
    return !(*this == other);
}

namespace {

// python's own types are converted by overload and are not in the registry
template <class... T>
struct _Builtins {
    static bool Convert(std::type_info const &type, void const *obj,
                        pxr_boost::python::object *result) {
        return ((type == typeid(T) &&
                 (*result = pxr_boost::python::object(
                     *static_cast<T const *>(obj)), true)) || ...);
    }
};

using _PythonBuiltins = _Builtins<
    bool, char, signed char, unsigned char, short, unsigned short,
    int, unsigned int, long, unsigned long, long long, unsigned long long,
    float, double, char const *, std::string, std::wstring>;

}

TfPyObjWrapper
Tf_PyObjWrapperFromHeldObject(std::type_info const &type, void const *obj)
{
    namespace bp = pxr_boost::python;

    TfPyLock lock;

    bp::object result;
    if (_PythonBuiltins::Convert(type, obj, &result)) {
        return result;
    }

    // a type nobody wrapped raises the same error it does with python on
    return bp::object(bp::handle<>(
        bp::converter::registry::lookup(bp::type_info(type)).to_python(obj)));
}

PXR_NAMESPACE_CLOSE_SCOPE

#else

PXR_NAMESPACE_OPEN_SCOPE

TfPyObjWrapper
Tf_PyObjWrapperFromHeldObject(std::type_info const &, void const *)
{
    return {};
}

PXR_NAMESPACE_CLOSE_SCOPE

#endif // PXR_PYTHON_SUPPORT_ENABLED
