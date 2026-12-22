use sha2::{Digest, Sha256};
/// Content-Addressable Asset Registry
///
/// Implements "The Vault" - a novel asset management system where assets
/// are identified by their content hash (SHA-256) rather than file paths.
use std::collections::HashMap;
use std::path::PathBuf;
use std::sync::Arc;

use crate::rdf::{AttributeValue, RdfDocument, RdfNode};

/// Content hash (SHA-256) used to uniquely identify assets
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub struct AssetHash([u8; 32]);

impl AssetHash {
    /// Compute hash from content
    pub fn from_bytes(content: &[u8]) -> Self {
        let mut hasher = Sha256::new();
        hasher.update(content);
        let result = hasher.finalize();
        let mut hash = [0u8; 32];
        hash.copy_from_slice(&result);
        AssetHash(hash)
    }

    /// Compute hash from string content
    pub fn from_text(content: &str) -> Self {
        Self::from_bytes(content.as_bytes())
    }

    /// Get hash as hex string
    pub fn to_hex(&self) -> String {
        self.0
            .iter()
            .map(|b| format!("{:02x}", b))
            .collect::<String>()
    }

    /// Parse from hex string
    pub fn from_hex(hex: &str) -> Result<Self, AssetError> {
        // Checking the characters first also keeps the slicing below on
        // character boundaries.
        if hex.len() != 64 || !hex.bytes().all(|b| b.is_ascii_hexdigit()) {
            return Err(AssetError::InvalidHash(
                "Hash must be 64 hex characters".into(),
            ));
        }

        let mut hash = [0u8; 32];
        for i in 0..32 {
            let byte_str = &hex[i * 2..i * 2 + 2];
            hash[i] = u8::from_str_radix(byte_str, 16)
                .map_err(|_| AssetError::InvalidHash("Invalid hex character".into()))?;
        }

        Ok(AssetHash(hash))
    }
}

impl std::fmt::Display for AssetHash {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "{}", self.to_hex())
    }
}

/// Asset types supported by the registry
#[derive(Debug, Clone)]
pub enum Asset {
    /// RDF scene/component document
    Rdf(RdfDocument),
    /// Raw SVG markup
    Svg(String),
    /// Generic text content
    Text(String),
}

impl Asset {
    /// Calculate the content hash of this asset.
    ///
    /// Equal assets always hash equally, in this process or any other. The kind
    /// of asset is part of the hash, so an SVG and a text file with the same
    /// characters stay separate. RDF is hashed by meaning: comments, line
    /// numbers and attribute order make no difference.
    pub fn hash(&self) -> AssetHash {
        let mut hasher = Sha256::new();
        match self {
            Asset::Rdf(doc) => {
                hash_text(&mut hasher, "rdf");
                hash_nodes(&mut hasher, &doc.roots);
            }
            Asset::Svg(content) => {
                hash_text(&mut hasher, "svg");
                hash_text(&mut hasher, content);
            }
            Asset::Text(content) => {
                hash_text(&mut hasher, "text");
                hash_text(&mut hasher, content);
            }
        }
        AssetHash(hasher.finalize().into())
    }
}

// Everything variable-length is preceded by its length, so that no two
// different documents can feed the hasher the same bytes.

fn hash_len(hasher: &mut Sha256, len: usize) {
    hasher.update((len as u64).to_le_bytes());
}

fn hash_text(hasher: &mut Sha256, text: &str) {
    hash_len(hasher, text.len());
    hasher.update(text);
}

fn hash_floats(hasher: &mut Sha256, values: &[f32]) {
    hash_len(hasher, values.len());
    for value in values {
        hasher.update(value.to_le_bytes());
    }
}

/// The entries of a map in key order; `HashMap`'s own order is random.
fn sorted<V>(map: &HashMap<String, V>) -> Vec<(&String, &V)> {
    let mut entries: Vec<_> = map.iter().collect();
    entries.sort_unstable_by_key(|(key, _)| *key);
    entries
}

fn hash_nodes(hasher: &mut Sha256, nodes: &[RdfNode]) {
    hash_len(hasher, nodes.len());
    for node in nodes {
        hash_text(hasher, &node.element.to_string());

        hash_len(hasher, node.attributes.len());
        for (name, value) in sorted(&node.attributes) {
            hash_text(hasher, name);
            // The text as written, or empty if only the typed value exists.
            hash_text(hasher, node.source.get(name).map_or("", String::as_str));
            hash_value(hasher, value);
        }

        hash_nodes(hasher, &node.children);
    }
}

fn hash_value(hasher: &mut Sha256, value: &AttributeValue) {
    match value {
        AttributeValue::String(text) => {
            hash_text(hasher, "string");
            hash_text(hasher, text);
        }
        AttributeValue::Float(x) => {
            hash_text(hasher, "float");
            hash_floats(hasher, &[*x]);
        }
        AttributeValue::Point2D(x, y) => {
            hash_text(hasher, "point2");
            hash_floats(hasher, &[*x, *y]);
        }
        AttributeValue::Point3D(x, y, z) => {
            hash_text(hasher, "point3");
            hash_floats(hasher, &[*x, *y, *z]);
        }
        AttributeValue::Animation(animation) => {
            hash_text(hasher, "animation");
            hash_text(hasher, &format!("{:?}", animation.anim_type));
            hash_floats(hasher, &animation.from);
            hash_floats(hasher, &animation.to);
            hash_text(hasher, &format!("{:?}", animation.duration));
        }
        AttributeValue::Object(fields) => {
            hash_text(hasher, "object");
            hash_len(hasher, fields.len());
            for (name, x) in sorted(fields) {
                hash_text(hasher, name);
                hash_floats(hasher, &[*x]);
            }
        }
        AttributeValue::Flex => hash_text(hasher, "flex"),
    }
}

/// Errors that can occur during asset operations
#[derive(Debug, Clone)]
pub enum AssetError {
    NotFound(AssetHash),
    InvalidHash(String),
    IoError(String),
    ParseError(String),
}

impl std::fmt::Display for AssetError {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        match self {
            AssetError::NotFound(hash) => write!(f, "Asset not found: {}", hash),
            AssetError::InvalidHash(msg) => write!(f, "Invalid hash: {}", msg),
            AssetError::IoError(msg) => write!(f, "I/O error: {}", msg),
            AssetError::ParseError(msg) => write!(f, "Parse error: {}", msg),
        }
    }
}

impl std::error::Error for AssetError {}

/// Content-addressable asset registry
pub struct AssetRegistry {
    /// Content-addressable storage: hash → asset
    store: HashMap<AssetHash, Arc<Asset>>,
    /// Path-to-hash mapping for convenience lookups
    path_index: HashMap<PathBuf, AssetHash>,
    /// Dependency graph: asset → list of dependency hashes
    dependencies: HashMap<AssetHash, Vec<AssetHash>>,
    /// Reverse dependency graph: asset → list of dependent hashes.
    /// Always the exact inverse of `dependencies`.
    dependents: HashMap<AssetHash, Vec<AssetHash>>,
}

impl Default for AssetRegistry {
    fn default() -> Self {
        Self::new()
    }
}

impl AssetRegistry {
    pub fn new() -> Self {
        Self {
            store: HashMap::new(),
            path_index: HashMap::new(),
            dependencies: HashMap::new(),
            dependents: HashMap::new(),
        }
    }

    /// Insert an asset into the registry
    /// Returns the content hash
    pub fn insert(&mut self, asset: Asset) -> AssetHash {
        let hash = asset.hash();
        self.store.insert(hash, Arc::new(asset));
        hash
    }

    /// Insert an asset with an associated path
    pub fn insert_with_path(&mut self, asset: Asset, path: PathBuf) -> AssetHash {
        let hash = self.insert(asset);
        self.path_index.insert(path, hash);
        hash
    }

    /// Get an asset by its hash
    pub fn get(&self, hash: &AssetHash) -> Option<Arc<Asset>> {
        self.store.get(hash).cloned()
    }

    /// Get an asset by its path (if indexed)
    pub fn get_by_path(&self, path: &PathBuf) -> Option<Arc<Asset>> {
        self.path_index.get(path).and_then(|hash| self.get(hash))
    }

    /// Get the hash associated with a path
    pub fn get_hash_by_path(&self, path: &PathBuf) -> Option<AssetHash> {
        self.path_index.get(path).copied()
    }

    /// Remove an asset from the registry
    pub fn remove(&mut self, hash: &AssetHash) -> Option<Arc<Asset>> {
        // Remove from main store
        let asset = self.store.remove(hash);

        // Remove from path index
        self.path_index.retain(|_, h| h != hash);

        // Remove what this asset depended on. Assets that depend on it still
        // do, and must still be found when it comes back.
        self.set_dependencies(*hash, Vec::new());

        asset
    }

    /// Set the dependencies of an asset, replacing any it had before
    pub fn set_dependencies(&mut self, asset: AssetHash, deps: Vec<AssetHash>) {
        for old in self.dependencies.remove(&asset).unwrap_or_default() {
            if let Some(dependents) = self.dependents.get_mut(&old) {
                dependents.retain(|dependent| *dependent != asset);
                if dependents.is_empty() {
                    self.dependents.remove(&old);
                }
            }
        }

        let mut unique = Vec::with_capacity(deps.len());
        for dep in deps {
            if !unique.contains(&dep) {
                unique.push(dep);
                self.dependents.entry(dep).or_default().push(asset);
            }
        }
        if !unique.is_empty() {
            self.dependencies.insert(asset, unique);
        }
    }

    /// Get dependencies of an asset
    pub fn get_dependencies(&self, hash: &AssetHash) -> Option<&[AssetHash]> {
        self.dependencies.get(hash).map(|v| v.as_slice())
    }

    /// Get dependents of an asset (assets that depend on this one)
    pub fn get_dependents(&self, hash: &AssetHash) -> Option<&[AssetHash]> {
        self.dependents.get(hash).map(|v| v.as_slice())
    }

    /// Get all assets that need to be reloaded if this asset changes
    pub fn get_cascade_reload(&self, hash: &AssetHash) -> Vec<AssetHash> {
        let mut to_reload = vec![*hash];
        let mut visited = std::collections::HashSet::new();
        visited.insert(*hash);

        let mut i = 0;
        while i < to_reload.len() {
            let current = to_reload[i];
            if let Some(deps) = self.get_dependents(&current) {
                for dep in deps {
                    if visited.insert(*dep) {
                        to_reload.push(*dep);
                    }
                }
            }
            i += 1;
        }

        to_reload
    }

    /// Get the total number of assets in the registry
    pub fn len(&self) -> usize {
        self.store.len()
    }

    /// Check if the registry is empty
    pub fn is_empty(&self) -> bool {
        self.store.is_empty()
    }

    /// Clear all assets from the registry
    pub fn clear(&mut self) {
        self.store.clear();
        self.path_index.clear();
        self.dependencies.clear();
        self.dependents.clear();
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_asset_hash() {
        let hash1 = AssetHash::from_text("Hello, World!");
        let hash2 = AssetHash::from_text("Hello, World!");
        let hash3 = AssetHash::from_text("Different content");

        assert_eq!(hash1, hash2);
        assert_ne!(hash1, hash3);
    }

    #[test]
    fn test_hash_hex_conversion() {
        let hash = AssetHash::from_text("test");
        let hex = hash.to_hex();
        let parsed = AssetHash::from_hex(&hex).unwrap();

        assert_eq!(hash, parsed);
    }

    #[test]
    fn test_registry_insert_get() {
        let mut registry = AssetRegistry::new();

        let content = "Test SVG content";
        let asset = Asset::Svg(content.to_string());
        let hash = registry.insert(asset);

        let retrieved = registry.get(&hash).unwrap();
        match retrieved.as_ref() {
            Asset::Svg(s) => assert_eq!(s, content),
            _ => panic!("Wrong asset type"),
        }
    }

    #[test]
    fn test_path_indexing() {
        let mut registry = AssetRegistry::new();

        let path = PathBuf::from("test.svg");
        let asset = Asset::Svg("content".to_string());
        let hash = registry.insert_with_path(asset, path.clone());

        let retrieved_hash = registry.get_hash_by_path(&path).unwrap();
        assert_eq!(hash, retrieved_hash);

        let retrieved_asset = registry.get_by_path(&path).unwrap();
        match retrieved_asset.as_ref() {
            Asset::Svg(s) => assert_eq!(s, "content"),
            _ => panic!("Wrong asset type"),
        }
    }

    #[test]
    fn test_dependency_tracking() {
        let mut registry = AssetRegistry::new();

        let dep1 = registry.insert(Asset::Text("dep1".into()));
        let dep2 = registry.insert(Asset::Text("dep2".into()));
        let parent = registry.insert(Asset::Text("parent".into()));

        registry.set_dependencies(parent, vec![dep1, dep2]);

        let deps = registry.get_dependencies(&parent).unwrap();
        assert_eq!(deps.len(), 2);
        assert!(deps.contains(&dep1));
        assert!(deps.contains(&dep2));

        let dependents = registry.get_dependents(&dep1).unwrap();
        assert_eq!(dependents.len(), 1);
        assert_eq!(dependents[0], parent);
    }

    fn rdf(source: &str) -> Asset {
        Asset::Rdf(crate::rdf::parse_document(source).unwrap())
    }

    #[test]
    fn test_rdf_hash_is_stable_across_parses() {
        // Six attributes give HashMap 720 orders to choose from.
        let source = "window:::title[a]::sdims[1,1]::fill[#fff]::stack[p]::id[q]::orbit[a:1,b:2]";
        let first = rdf(source).hash();
        for _ in 0..50 {
            assert_eq!(rdf(source).hash(), first);
        }
        // Pinned, so that an accidental change to the encoding is noticed:
        // stored hashes would stop matching.
        assert_eq!(
            rdf("window:::title[a]").hash().to_hex(),
            "b262eba709409b586aefcf8c0b13a293619bf564d36ffff545a0995202a13b46"
        );
    }

    #[test]
    fn test_rdf_hash_follows_meaning() {
        let base = rdf("window:::title[a]::id[b]\n\tpane:::id[p]\n").hash();
        for same in [
            "window:::id[b]::title[a]\n\tpane:::id[p]\n",
            "# note\n\nwindow:::title[a]::id[b]\n    pane:::id[p]\n",
        ] {
            assert_eq!(rdf(same).hash(), base, "{same:?}");
        }
        for different in [
            "window:::title[b]::id[a]\n\tpane:::id[p]\n",
            "window:::title[a]::id[b]\npane:::id[p]\n",
            "window:::title[a]::id[b]\n\twidget:::id[p]\n",
            "window:::title[ab]::id[]\n\tpane:::id[p]\n",
        ] {
            assert_ne!(rdf(different).hash(), base, "{different:?}");
        }
        // The same number, but a different label.
        assert_ne!(
            rdf("text:::value[1]").hash(),
            rdf("text:::value[1.0]").hash()
        );
    }

    #[test]
    fn test_asset_kinds_do_not_collide() {
        let mut registry = AssetRegistry::new();
        let svg = registry.insert(Asset::Svg("same".into()));
        let text = registry.insert(Asset::Text("same".into()));
        assert!(matches!(*registry.get(&svg).unwrap(), Asset::Svg(_)));
        assert!(matches!(*registry.get(&text).unwrap(), Asset::Text(_)));
    }

    #[test]
    fn test_from_hex_rejects_malformed_input() {
        let multibyte = format!("a{}a", "é".repeat(31)); // 64 bytes
        let signs = "+1".repeat(32); // from_str_radix accepts a sign
        for bad in ["", "abc", &multibyte, &signs, &"g".repeat(64)] {
            assert!(AssetHash::from_hex(bad).is_err(), "{bad}");
        }
    }

    #[test]
    fn test_changing_dependencies_drops_the_old_ones() {
        let mut registry = AssetRegistry::new();
        let [a, b, parent] = ["a", "b", "parent"].map(|t| registry.insert(Asset::Text(t.into())));

        registry.set_dependencies(parent, vec![a, a]);
        assert_eq!(registry.get_dependents(&a), Some(&[parent][..]));

        registry.set_dependencies(parent, vec![b]);
        assert_eq!(registry.get_cascade_reload(&a), [a]);
        assert_eq!(registry.get_cascade_reload(&b), [b, parent]);

        // The parent still needs `b` after `b` is removed, but not vice versa.
        registry.remove(&b);
        assert_eq!(registry.get_dependents(&b), Some(&[parent][..]));
        registry.remove(&parent);
        assert_eq!(registry.get_dependents(&b), None);
    }

    #[test]
    fn test_cascade_reload() {
        let mut registry = AssetRegistry::new();

        // Create dependency chain: A -> B -> C
        let a = registry.insert(Asset::Text("A".into()));
        let b = registry.insert(Asset::Text("B".into()));
        let c = registry.insert(Asset::Text("C".into()));

        registry.set_dependencies(b, vec![a]);
        registry.set_dependencies(c, vec![b]);

        let cascade = registry.get_cascade_reload(&a);
        assert_eq!(cascade.len(), 3);
        assert!(cascade.contains(&a));
        assert!(cascade.contains(&b));
        assert!(cascade.contains(&c));
    }
}
