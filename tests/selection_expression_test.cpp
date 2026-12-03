#include "selection_expression.hpp"

#include <cstddef>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace {

void expect(bool condition, const std::string& message) {
    if(!condition) throw std::runtime_error(message);
}

void expect_indices(
    std::string_view input,
    std::size_t candidate_count,
    std::vector<std::size_t> expected,
    SelectionExpressionGrammar grammar = SelectionExpressionGrammar::NumericOnly) {
    const SelectionExpressionParseResult parsed =
        parse_selection_expression(input, candidate_count, grammar);
    expect(parsed.issues.empty(), std::string(input) + ": parse failed");
    const NormalizedSelectionExpressionResult normalized =
        normalize_selection_expression(parsed.expression, candidate_count);
    const auto* indices = std::get_if<std::vector<std::size_t>>(&normalized);
    expect(indices != nullptr, std::string(input) + ": normalize failed");
    expect(*indices == expected, std::string(input) + ": indices differ");
}

void expect_invalid(
    std::string_view input,
    std::size_t candidate_count,
    SelectionExpressionIssueKind expected) {
    const SelectionExpressionParseResult parsed =
        parse_selection_expression(input, candidate_count);
    expect(!parsed.issues.empty(), std::string(input) + ": expected invalid");
    expect(
        parsed.issues.front().kind == expected,
        std::string(input) + ": issue kind differs");
}

void expect_empty_result(
    std::string_view input, std::size_t candidate_count,
    SelectionExpressionGrammar grammar = SelectionExpressionGrammar::NumericOnly) {
    const SelectionExpressionParseResult parsed =
        parse_selection_expression(input, candidate_count, grammar);
    expect(parsed.issues.empty(), std::string(input) + ": parse failed");
    const NormalizedSelectionExpressionResult normalized =
        normalize_selection_expression(parsed.expression, candidate_count);
    const auto* issue = std::get_if<SelectionExpressionIssue>(&normalized);
    expect(
        issue != nullptr &&
            issue->kind ==
                SelectionExpressionIssueKind::EmptyResultAfterExclusion &&
            issue->token.empty() && issue->offset == 0,
        std::string(input) + ": empty result kind differs");
}

void test_valid_syntax_and_canonicalization() {
    const std::vector<std::pair<std::string_view, std::vector<std::size_t>>>
        cases{
            {"1", {1}},
            {"2", {2}},
            {"1 3", {1, 3}},
            {"1,3", {1, 3}},
            {"1-3", {1, 2, 3}},
            {"1-2,4", {1, 2, 4}},
            {"1-3 5", {1, 2, 3, 5}},
            {"1-3,5", {1, 2, 3, 5}},
            {"1 3-5", {1, 3, 4, 5}},
            {"1 2,4-6", {1, 2, 4, 5, 6}},
            {"^4", {1, 2, 3, 5, 6}},
            {"^2-4", {1, 5, 6}},
            {"1-5,^3", {1, 2, 4, 5}},
            {"1-3 5 ^2", {1, 3, 5}},
            {"3,1,2", {1, 2, 3}},
            {"1,1,2", {1, 2}},
            {"1 2 1", {1, 2}},
            {"1-2,2", {1, 2}},
            {"1-5 ^3", {1, 2, 4, 5}},
            {"^3 1-5", {1, 2, 4, 5}},
            {"1-3 ^2", {1, 3}},
            {"^2 1-3", {1, 3}},
            {"1, 2", {1, 2}},
            {"1 , 2", {1, 2}},
            {"\t1\v2,4-6\f", {1, 2, 4, 5, 6}},
    };
    for(const auto& [input, expected] : cases) {
        expect_indices(input, 6, expected);
    }
    expect_indices("^4", 5, {1, 2, 3, 5});
    expect_indices("^2-4", 5, {1, 5});
}

void test_invalid_and_empty_result() {
    using Kind = SelectionExpressionIssueKind;
    for(std::string_view input :
        {"0", "7", "^7", "9999999999999999999999999999"}) {
        expect_invalid(input, 6, Kind::IndexOutOfRange);
    }
    for(std::string_view input : {"3-1", "^4-2"}) {
        expect_invalid(input, 6, Kind::DescendingRange);
    }
    for(std::string_view input :
        {"1-", "-3", "^", "^^3", "^ 3", "foo", "1 - 3",
         "1- 3", "1 -3", "1,@group", "^@group"}) {
        expect_invalid(input, 6, Kind::MalformedToken);
    }
    for(std::string_view input : {"1,,3", ",1", "1,", "1, ,2"}) {
        expect_invalid(input, 6, Kind::EmptyCommaField);
    }
    expect_invalid("^6", 5, Kind::IndexOutOfRange);
    expect_empty_result("^1-5", 5);
    expect_empty_result("1,^1", 5);

    const SelectionExpressionParseResult blank =
        parse_selection_expression(" \t", 5);
    expect(blank.issues.empty(), "empty text had numeric parse issues");
    const NormalizedSelectionExpressionResult normalized_blank =
        normalize_selection_expression(blank.expression, 5);
    const auto* blank_issue =
        std::get_if<SelectionExpressionIssue>(&normalized_blank);
    expect(
        blank_issue != nullptr &&
            blank_issue->kind == Kind::MalformedToken,
        "empty numeric expression selected every candidate");
}

void test_all_selector() {
    constexpr auto grammar = SelectionExpressionGrammar::NumericWithAll;
    for(std::string_view input :
        {"a", "A", "all", "ALL", "All", "a,3", "3-5 a", "a all A"}) {
        expect_indices(input, 5, {1, 2, 3, 4, 5}, grammar);
    }
    expect_indices("a ^2", 5, {1, 3, 4, 5}, grammar);
    expect_indices("^2 a", 5, {1, 3, 4, 5}, grammar);
    expect_indices("all,^2-4", 5, {1, 5}, grammar);
    expect_indices("  3-4, aLl\t^4\v^2   ", 5, {1, 3, 5}, grammar);
    expect_indices("1-3 ^2", 5, {1, 3}, grammar);
    expect_indices("^2", 5, {1, 3, 4, 5}, grammar);
    expect_empty_result("a ^1-5", 5, grammar);

    const auto blank = parse_selection_expression(" \t", 5, grammar);
    const auto exclude_only = parse_selection_expression("^2", 5, grammar);
    const auto all = parse_selection_expression("all A aLl ^2", 5, grammar);
    expect(blank.issues.empty() && !blank.expression.includes_all &&
               blank.expression.include_indices.empty() &&
               blank.expression.exclude_indices.empty(),
           "blank input became an explicit all selector");
    expect(exclude_only.issues.empty() && !exclude_only.expression.includes_all,
           "exclude-only became an explicit all selector");
    expect(all.issues.empty() && all.expression.includes_all &&
               all.expression.include_indices.empty() &&
               all.expression.exclude_indices == std::vector<std::size_t>{2},
           "duplicate all selectors changed the explicit indices");

    for(std::string_view input : {"a", "ALL", "1 a"}) {
        expect_invalid(input, 5, SelectionExpressionIssueKind::MalformedToken);
    }
}

void expect_issue(
    const SelectionExpressionIssue& actual,
    const SelectionExpressionIssue& expected,
    std::string_view input) {
    expect(actual.kind == expected.kind && actual.token == expected.token &&
               actual.offset == expected.offset,
           std::string(input) + ": issue kind, token or byte offset differs");
}

void test_invalid_all_expressions_and_offsets() {
    using Kind = SelectionExpressionIssueKind;
    constexpr auto grammar = SelectionExpressionGrammar::NumericWithAll;
    const std::vector<std::pair<std::string_view, SelectionExpressionIssue>> cases{
        {"^a", {Kind::MalformedToken, "^a", 0}},
        {"^all", {Kind::MalformedToken, "^all", 0}},
        {"a-3", {Kind::MalformedToken, "a-3", 0}},
        {"all-3", {Kind::MalformedToken, "all-3", 0}},
        {"aa", {Kind::MalformedToken, "aa", 0}},
        {"allow", {Kind::MalformedToken, "allow", 0}},
        {"a,", {Kind::EmptyCommaField, ",", 1}},
        {",all", {Kind::EmptyCommaField, ",", 0}},
        {"a,,2", {Kind::EmptyCommaField, ",", 2}},
        {"a 0", {Kind::IndexOutOfRange, "0", 2}},
        {"a 99", {Kind::IndexOutOfRange, "99", 2}},
        {"a 3-1", {Kind::DescendingRange, "3-1", 2}},
        {"a foo", {Kind::MalformedToken, "foo", 2}},
        {"a q", {Kind::MalformedToken, "q", 2}},
        {"q,a", {Kind::MalformedToken, "q", 0}},
        {"a quit", {Kind::MalformedToken, "quit", 2}},
        {"a cancel", {Kind::MalformedToken, "cancel", 2}},
        {"Ａ", {Kind::MalformedToken, "Ａ", 0}},
        {"a\u00a02", {Kind::MalformedToken, "a\u00a02", 0}},
    };
    for(const auto& [input, expected] : cases) {
        const auto parsed = parse_selection_expression(input, 5, grammar);
        expect(parsed.issues.size() == 1, std::string(input) + ": issue count differs");
        expect_issue(parsed.issues.front(), expected, input);
    }

    const auto multiple = parse_selection_expression("a,, 0 foo", 5, grammar);
    expect(multiple.issues.size() == 3, "all suppressed one or more issues");
    expect_issue(multiple.issues[0], {Kind::EmptyCommaField, ",", 2}, "first issue");
    expect_issue(multiple.issues[1], {Kind::IndexOutOfRange, "0", 4}, "second issue");
    expect_issue(multiple.issues[2], {Kind::MalformedToken, "foo", 6}, "third issue");
}

void test_all_candidate_count_boundaries() {
    using Kind = SelectionExpressionIssueKind;
    constexpr auto grammar = SelectionExpressionGrammar::NumericWithAll;
    const auto no_candidates = parse_selection_expression("\tAll", 0, grammar);
    expect(no_candidates.issues.size() == 1 && !no_candidates.expression.includes_all,
           "all was accepted with zero candidates");
    expect_issue(no_candidates.issues.front(), {Kind::IndexOutOfRange, "All", 1}, "zero candidates");
    expect_indices("a", 1, {1}, grammar);
    expect_indices("all", 1, {1}, grammar);
    expect_empty_result("a ^1", 1, grammar);

    const std::vector<std::pair<SelectionExpression, std::size_t>> invalid{
        {{{}, {}, true}, 0},
        {{{0}, {}, true}, 5},
        {{{}, {6}, true}, 5},
    };
    for(const auto& [expression, count] : invalid) {
        const auto normalized = normalize_selection_expression(expression, count);
        const auto* issue = std::get_if<SelectionExpressionIssue>(&normalized);
        expect(issue != nullptr, "invalid explicit all normalized successfully");
        expect_issue(*issue, {Kind::IndexOutOfRange, "", 0}, "manual expression");
    }
    const auto numeric = normalize_selection_expression(SelectionExpression{{2}, {}}, 5);
    const auto* indices = std::get_if<std::vector<std::size_t>>(&numeric);
    expect(indices != nullptr && *indices == std::vector<std::size_t>{2},
           "two-field aggregate initialization enabled all");
}

} // namespace

int main() {
    try {
        test_valid_syntax_and_canonicalization();
        test_invalid_and_empty_result();
        test_all_selector();
        test_invalid_all_expressions_and_offsets();
        test_all_candidate_count_boundaries();
    } catch(const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
