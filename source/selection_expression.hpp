#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

// Candidate indices are one-origin. Callers add domain-specific includes
// before normalization.
struct SelectionExpression {
    std::vector<std::size_t> include_indices;
    std::vector<std::size_t> exclude_indices;
    bool includes_all = false;
};

enum class SelectionExpressionGrammar {
    NumericOnly,
    NumericWithAll
};

enum class SelectionExpressionIssueKind {
    MalformedToken,
    EmptyCommaField,
    IndexOutOfRange,
    DescendingRange,
    EmptyResultAfterExclusion
};

struct SelectionExpressionIssue {
    SelectionExpressionIssueKind kind;
    std::string token;
    std::size_t offset = 0;
};

struct SelectionExpressionParseResult {
    SelectionExpression expression;
    std::vector<SelectionExpressionIssue> issues;
};

// Empty text yields an empty expression; cancellation belongs to the session.
SelectionExpressionParseResult parse_selection_expression(
    std::string_view input, std::size_t candidate_count,
    SelectionExpressionGrammar grammar = SelectionExpressionGrammar::NumericOnly);

using NormalizedSelectionExpressionResult = std::variant<
    std::vector<std::size_t>, SelectionExpressionIssue>;

// Explicit all and exclude-only expressions start with all candidates.
// Excludes always win.
NormalizedSelectionExpressionResult normalize_selection_expression(
    const SelectionExpression& expression, std::size_t candidate_count);
