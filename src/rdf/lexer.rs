//! RDF Lexer - Tokenizes RDF files into a stream of tokens
//!
//! Handles the syntax:
//! - ::: separates element from attributes
//! - :: separates attributes
//! - [value] contains attribute values
//! - ~, {~} and [~] are animation modifiers
//! - Indentation (tabs, or 4 spaces per level) for hierarchy
//!
//! The lexer never fails and always terminates: malformed input becomes an
//! [`TokenType::Invalid`] token, which the parser reports with its line number.

/// A token produced by the lexer
#[derive(Debug, Clone, PartialEq)]
pub struct Token {
    pub token_type: TokenType,
    pub value: String,
    pub line: usize,
    pub column: usize,
}

/// Token types
#[derive(Debug, Clone, PartialEq, Eq)]
pub enum TokenType {
    /// Element class name (window, pane, widget, text, shape3d)
    Element,
    /// ::: separator between element and attributes
    ElementSeparator,
    /// :: separator between attributes
    AttributeSeparator,
    /// Attribute name
    AttributeName,
    /// [ opening bracket
    OpenBracket,
    /// ] closing bracket
    CloseBracket,
    /// Value inside brackets, or a bare number after ~
    Value,
    /// { opening brace (for {~})
    OpenBrace,
    /// } closing brace
    CloseBrace,
    /// ~ tilde (animation modifier)
    Tilde,
    /// Indentation level of a line that has content
    Indent,
    /// End of line
    Newline,
    /// End of file
    Eof,
    /// Comment line (starts with #)
    Comment,
    /// Malformed input; the token value is the error message
    Invalid,
}

/// Lexer state machine
pub struct Lexer<'a> {
    chars: std::iter::Peekable<std::str::Chars<'a>>,
    line: usize,
    column: usize,
    at_line_start: bool,
    in_brackets: bool,
}

impl<'a> Lexer<'a> {
    pub fn new(input: &'a str) -> Self {
        // Editors on Windows commonly prepend a byte order mark.
        let input = input.strip_prefix('\u{feff}').unwrap_or(input);
        Self {
            chars: input.chars().peekable(),
            line: 1,
            column: 0,
            at_line_start: true,
            in_brackets: false,
        }
    }

    fn peek(&mut self) -> Option<char> {
        self.chars.peek().copied()
    }

    /// Whether the unread input starts with `prefix`.
    fn lookahead(&self, prefix: &str) -> bool {
        let mut rest = self.chars.clone();
        prefix.chars().all(|expected| rest.next() == Some(expected))
    }

    fn advance(&mut self) -> Option<char> {
        let ch = self.chars.next()?;
        if ch == '\n' {
            self.line += 1;
            self.column = 0;
            self.at_line_start = true;
        } else {
            self.column += 1;
        }
        Some(ch)
    }

    fn take_while(&mut self, keep: impl Fn(char) -> bool) -> String {
        let mut taken = String::new();
        while let Some(c) = self.peek().filter(|c| keep(*c)) {
            taken.push(c);
            self.advance();
        }
        taken
    }

    fn make_token(&self, token_type: TokenType, value: impl Into<String>) -> Token {
        Token {
            token_type,
            value: value.into(),
            line: self.line,
            column: self.column,
        }
    }

    /// Consume one character as a token of its own.
    fn symbol(&mut self, token_type: TokenType) -> Token {
        let value = self.advance().map(String::from).unwrap_or_default();
        self.make_token(token_type, value)
    }

    /// Read leading whitespace. Blank and comment-only lines carry no
    /// structure, so they produce no indent token however they are indented.
    fn read_indent(&mut self) -> Option<Token> {
        let whitespace = self.take_while(|c| c == '\t' || c == ' ');
        if whitespace.is_empty() || matches!(self.peek(), None | Some('\n' | '\r' | '#')) {
            return None;
        }

        let tabs = whitespace.chars().filter(|c| *c == '\t').count();
        let spaces = whitespace.len() - tabs;
        // Continuation lines (`::attr[…]`) attach to the line above, so people
        // align them by eye; only element lines need exact levels.
        if !spaces.is_multiple_of(4) && self.peek() != Some(':') {
            return Some(self.make_token(
                TokenType::Invalid,
                format!("indented by {spaces} spaces; use tabs or 4 spaces per level"),
            ));
        }
        Some(self.make_token(TokenType::Indent, (tabs + spaces / 4).to_string()))
    }

    fn read_name(&mut self) -> Token {
        let name = self.take_while(|c| c.is_alphanumeric() || c == '_' || c == '-');
        if self.lookahead(":::") {
            self.make_token(TokenType::Element, name)
        } else {
            self.make_token(TokenType::AttributeName, name)
        }
    }

    /// Read the next token inside `[…]`. Every path either consumes input or
    /// leaves the brackets, so an unclosed bracket cannot loop.
    fn read_bracket_content(&mut self) -> Token {
        match self.peek() {
            Some(']') => {
                self.in_brackets = false;
                self.symbol(TokenType::CloseBracket)
            }
            None | Some('\n') => {
                self.in_brackets = false;
                self.make_token(
                    TokenType::Invalid,
                    "unclosed `[`: expected `]` on this line",
                )
            }
            Some('~') if self.lookahead("~]") => self.symbol(TokenType::Tilde),
            Some(_) => {
                let mut value = String::new();
                let mut depth = 0usize;
                while let Some(c) = self.peek() {
                    match c {
                        '\n' => break,
                        ']' if depth == 0 => break,
                        ']' => depth -= 1,
                        '[' => depth += 1,
                        _ => {}
                    }
                    value.push(c);
                    self.advance();
                }
                self.make_token(TokenType::Value, value)
            }
        }
    }

    fn next_token(&mut self) -> Option<Token> {
        if self.in_brackets {
            return Some(self.read_bracket_content());
        }

        if self.at_line_start {
            self.at_line_start = false;
            if let Some(indent) = self.read_indent() {
                return Some(indent);
            }
        }

        self.take_while(|c| matches!(c, ' ' | '\t' | '\r'));

        Some(match self.peek()? {
            '#' => {
                let comment = self.take_while(|c| c != '\n');
                self.make_token(TokenType::Comment, comment)
            }
            '\n' => {
                let token = self.make_token(TokenType::Newline, "\n");
                self.advance();
                token
            }
            ':' => {
                let colons = self.take_while(|c| c == ':');
                match colons.len() {
                    2 => self.make_token(TokenType::AttributeSeparator, colons),
                    3 => self.make_token(TokenType::ElementSeparator, colons),
                    _ => self.make_token(
                        TokenType::Invalid,
                        format!("`{colons}` is not a separator; use `:::` or `::`"),
                    ),
                }
            }
            '[' => {
                self.in_brackets = true;
                self.symbol(TokenType::OpenBracket)
            }
            ']' => self.symbol(TokenType::CloseBracket),
            '{' => self.symbol(TokenType::OpenBrace),
            '}' => self.symbol(TokenType::CloseBrace),
            '~' => self.symbol(TokenType::Tilde),
            c if c.is_alphabetic() || c == '_' => self.read_name(),
            c if c.is_ascii_digit() || matches!(c, '-' | '+' | '.') => {
                let number =
                    self.take_while(|c| c.is_ascii_digit() || matches!(c, '-' | '+' | '.'));
                self.make_token(TokenType::Value, number)
            }
            c => {
                self.advance();
                self.make_token(
                    TokenType::Invalid,
                    format!("unexpected character `{}`", c.escape_default()),
                )
            }
        })
    }
}

impl<'a> Iterator for Lexer<'a> {
    type Item = Token;

    fn next(&mut self) -> Option<Self::Item> {
        self.next_token()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_basic_lexing() {
        let input = "window:::title[Test]";
        let lexer = Lexer::new(input);
        let tokens: Vec<Token> = lexer.collect();

        assert!(
            tokens
                .iter()
                .any(|t| t.token_type == TokenType::Element && t.value == "window")
        );
        assert!(
            tokens
                .iter()
                .any(|t| t.token_type == TokenType::ElementSeparator)
        );
        assert!(
            tokens
                .iter()
                .any(|t| t.token_type == TokenType::AttributeName && t.value == "title")
        );
    }

    #[test]
    fn test_indentation() {
        let input = "\tpane:::id[main]";
        let lexer = Lexer::new(input);
        let tokens: Vec<Token> = lexer.collect();

        let indent = tokens.iter().find(|t| t.token_type == TokenType::Indent);
        assert!(indent.is_some());
        assert_eq!(indent.unwrap().value, "1");
    }

    #[test]
    fn test_value_parsing() {
        let input = "widget:::origin[0.5,0.5]";
        let lexer = Lexer::new(input);
        let tokens: Vec<Token> = lexer.collect();

        let value = tokens.iter().find(|t| t.token_type == TokenType::Value);
        assert!(value.is_some());
        assert_eq!(value.unwrap().value, "0.5,0.5");
    }
}
