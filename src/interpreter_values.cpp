#include "interpreter_internal.hpp"

#include <iomanip>
#include <sstream>

namespace syn::interpreter_internal {

std::string valueToString(const Value& value) {
    if (const auto* stringValue = std::get_if<std::string>(&value)) {
        return *stringValue;
    }

    if (const auto* numberValue = std::get_if<double>(&value)) {
        std::ostringstream output;
        output << std::setprecision(15) << *numberValue;
        return output.str();
    }

    if (const auto* arrayValue = std::get_if<ArrayValue>(&value)) {
        std::string output = "[";

        for (std::size_t index = 0; index < arrayValue->size(); index++) {
            if (index > 0) {
                output += ", ";
            }

            output += valueToString((*arrayValue)[index]);
        }

        output += "]";
        return output;
    }

    if (const auto* objectValue = std::get_if<ObjectValue>(&value)) {
        std::string output = "{";
        std::size_t index = 0;

        for (const auto& [key, fieldValue] : *objectValue) {
            if (index > 0) {
                output += ", ";
            }

            output += "\"" + key + "\": " + valueToString(fieldValue);
            index++;
        }

        output += "}";
        return output;
    }

    throwRuntimeError("Runtime error: unsupported value.");
}

std::string valueTypeName(const Value& value) {
    if (std::holds_alternative<std::string>(value)) {
        return "string";
    }

    if (std::holds_alternative<double>(value)) {
        return "number";
    }

    if (std::holds_alternative<ArrayValue>(value)) {
        return "array";
    }

    if (std::holds_alternative<ObjectValue>(value)) {
        return "object";
    }

    return "unknown";
}

bool isTruthy(const Value& value) {
    if (const auto* stringValue = std::get_if<std::string>(&value)) {
        return !stringValue->empty();
    }

    if (const auto* numberValue = std::get_if<double>(&value)) {
        return *numberValue != 0.0;
    }

    if (const auto* arrayValue = std::get_if<ArrayValue>(&value)) {
        return !arrayValue->empty();
    }

    if (const auto* objectValue = std::get_if<ObjectValue>(&value)) {
        return !objectValue->empty();
    }

    throwRuntimeError("Runtime error: unsupported truthy value.");
}

double asNumber(const Value& value) {
    if (const auto* numberValue = std::get_if<double>(&value)) {
        return *numberValue;
    }

    if (const auto* stringValue = std::get_if<std::string>(&value)) {
        char* end = nullptr;
        const double result = std::strtod(stringValue->c_str(), &end);

        if (end != stringValue->c_str() && end != nullptr && *end == '\0') {
            return result;
        }
    }

    throwRuntimeError("Runtime error: expected a number, got " + valueTypeName(value) + ".");
}

bool valuesEqual(const Value& left, const Value& right) {
    if (left.index() != right.index()) {
        return false;
    }

    if (const auto* leftString = std::get_if<std::string>(&left)) {
        return *leftString == std::get<std::string>(right);
    }

    if (const auto* leftNumber = std::get_if<double>(&left)) {
        return *leftNumber == std::get<double>(right);
    }

    if (const auto* leftArray = std::get_if<ArrayValue>(&left)) {
        const auto& rightArray = std::get<ArrayValue>(right);

        if (leftArray->size() != rightArray.size()) {
            return false;
        }

        for (std::size_t index = 0; index < leftArray->size(); index++) {
            if (!valuesEqual((*leftArray)[index], rightArray[index])) {
                return false;
            }
        }

        return true;
    }

    if (const auto* leftObject = std::get_if<ObjectValue>(&left)) {
        const auto& rightObject = std::get<ObjectValue>(right);

        if (leftObject->size() != rightObject.size()) {
            return false;
        }

        for (const auto& [key, value] : *leftObject) {
            auto found = rightObject.find(key);

            if (found == rightObject.end() || !valuesEqual(value, found->second)) {
                return false;
            }
        }

        return true;
    }

    return false;
}

std::string asObjectKey(const Value& value) {
    if (const auto* stringValue = std::get_if<std::string>(&value)) {
        return *stringValue;
    }

    throwRuntimeError("Runtime error: object index must be a string.");
}

}  // namespace syn::interpreter_internal
