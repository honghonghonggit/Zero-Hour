# language: en
Feature: Adding
  In order to avoid mistakes

  @fast
  Scenario Outline: Add two numbers
    Given I have <a> and <b>
    When I add them
    Then I get <c>
    Examples:
      | a | b | c |
      | 1 | 2 | 3 |
      | 4 | 5 | 9 |
