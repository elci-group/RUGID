//! RDF (RUGID Definition File) Extrapolator
//!
//! This module parses `.rdf` files and converts them to the RUGID ontology system.
//!
//! # Architecture
//!
//! ```text
//! .rdf file → Lexer → Tokens → Parser → RdfAst → Converter → OntologicalNode
//! ```
//!
//! [`RdfLoader`] also loads `@ontology` scenes, which [`crate::gscene`] parses.

mod animation;
mod ast;
mod converter;
mod lexer;
pub mod loader;
mod parser;

pub use animation::{AnimationSpec, AnimationType, parse_animation};
pub use ast::{
    AnimationModifier, AnimationValue, AttributeValue, ElementClass, RdfDocument, RdfNode,
};
pub use converter::RdfConverter;
pub use lexer::{Lexer, Token, TokenType};
pub use loader::{
    AttributeAction, LoadedScene, RdfExtension, RdfLoader, SceneMetadata,
    extract_animations_from_rdf,
};
pub(crate) use parser::excerpt;
pub use parser::{MAX_DEPTH, Parser};

use std::fs::File;
use std::io::Read;
use std::path::Path;

/// Largest RDF source accepted, in bytes. The bundled template is about 16 KiB.
pub const MAX_SOURCE_BYTES: usize = 4 * 1024 * 1024;

/// Parse an RDF file and convert to OntologicalNode tree
pub fn parse_file(path: impl AsRef<Path>) -> Result<crate::ontology::OntologicalNode, RdfError> {
    parse_string(&read_source(path.as_ref())?)
}

/// Parse RDF content from a string
pub fn parse_string(content: &str) -> Result<crate::ontology::OntologicalNode, RdfError> {
    RdfConverter::new().convert(parse_document(content)?)
}

/// Parse RDF content to its syntax tree
pub fn parse_document(content: &str) -> Result<RdfDocument, RdfError> {
    if content.len() > MAX_SOURCE_BYTES {
        return Err(too_large());
    }
    if crate::gscene::is_ontology(content) {
        return Err(RdfError::Conversion(
            "this is an `@ontology` scene, which has no RDF tree; \
             load it with RdfLoader or gscene::parse"
                .to_string(),
        ));
    }
    Parser::new(Lexer::new(content).collect()).parse()
}

/// Read an RDF file without letting an oversized one exhaust memory.
pub(crate) fn read_source(path: &Path) -> Result<String, RdfError> {
    let io_error = |e: std::io::Error| RdfError::Io(format!("{}: {e}", path.display()));

    let mut source = String::new();
    File::open(path)
        .map_err(io_error)?
        .take(MAX_SOURCE_BYTES as u64 + 1)
        .read_to_string(&mut source)
        .map_err(io_error)?;
    Ok(source) // whoever parses it reports a source that hit the limit
}

pub(crate) fn too_large() -> RdfError {
    RdfError::Io(format!(
        "the source is larger than {MAX_SOURCE_BYTES} bytes"
    ))
}

/// Errors that can occur during RDF processing
#[derive(Debug, Clone)]
pub enum RdfError {
    Io(String),
    Lexer(String, usize),      // message, line
    Parser(String, usize),     // message, line
    Validation(String, usize), // message, line
    Conversion(String),
}

impl std::fmt::Display for RdfError {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        match self {
            RdfError::Io(msg) => write!(f, "IO Error: {}", msg),
            RdfError::Lexer(msg, line) => write!(f, "Lexer Error (line {}): {}", line, msg),
            RdfError::Parser(msg, line) => write!(f, "Parser Error (line {}): {}", line, msg),
            RdfError::Validation(msg, line) => {
                write!(f, "Validation Error (line {}): {}", line, msg)
            }
            RdfError::Conversion(msg) => write!(f, "Conversion Error: {}", msg),
        }
    }
}

impl std::error::Error for RdfError {}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_simple_parse() {
        let rdf = r#"
window:::title[Test]::sdims[100,100]
	pane:::id[main]::parent[Test]::origin[0,0]::extent[1.0,1.0]
"#;
        let result = parse_string(rdf);
        assert!(result.is_ok(), "Parse failed: {:?}", result.err());
    }
}
