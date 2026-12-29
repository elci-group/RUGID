//! Local Linux P0 Vault. Immutable typed objects; caller pins the manifest hash.
use super::AssetHash;
use std::{
    fs::{self, File, OpenOptions},
    io::{self, Read, Write},
    path::{Path, PathBuf},
    sync::atomic::{AtomicU64, Ordering},
};

const MAX_OBJECT: u64 = 8 * 1024 * 1024;
static TEMP_ID: AtomicU64 = AtomicU64::new(0);

#[derive(Clone, Copy)]
pub enum Kind {
    Assembly,
    Rgd,
    Manifest,
}
impl Kind {
    fn path(self) -> &'static str {
        match self {
            Self::Assembly => "assembly-v1",
            Self::Rgd => "rgd-v2",
            Self::Manifest => "manifest-v1",
        }
    }
}

pub fn invalid(why: &'static str) -> io::Error {
    io::Error::new(io::ErrorKind::InvalidData, why)
}

pub fn bounded_read(path: &Path, limit: u64) -> io::Result<Vec<u8>> {
    if !fs::symlink_metadata(path)?.file_type().is_file() {
        return Err(invalid("expected a regular file"));
    }
    let mut bytes = Vec::new();
    File::open(path)?.take(limit + 1).read_to_end(&mut bytes)?;
    if bytes.len() as u64 > limit {
        return Err(invalid("object exceeds byte budget"));
    }
    Ok(bytes)
}

pub fn parse_id(id: &str) -> io::Result<AssetHash> {
    if id.len() != 64
        || !id
            .bytes()
            .all(|b| b.is_ascii_digit() || (b'a'..=b'f').contains(&b))
    {
        return Err(invalid("expected lowercase SHA-256 object ID"));
    }
    AssetHash::from_hex(id).map_err(|_| invalid("malformed SHA-256"))
}

fn make_stage(path: &Path) -> io::Result<(PathBuf, File)> {
    loop {
        let tmp = path.join(format!(
            ".pending-{}-{}",
            std::process::id(),
            TEMP_ID.fetch_add(1, Ordering::Relaxed)
        ));
        match OpenOptions::new().create_new(true).write(true).open(&tmp) {
            Ok(file) => return Ok((tmp, file)),
            Err(e) if e.kind() == io::ErrorKind::AlreadyExists => continue,
            Err(e) => return Err(e),
        }
    }
}

pub struct RgdVault {
    root: PathBuf,
}
impl RgdVault {
    /// The directory must be privately controlled by the developer, not an untrusted mount.
    pub fn new(root: &Path) -> Self {
        Self { root: root.into() }
    }

    /// Read one complete release pointer; the caller must still verify the asset graph.
    pub fn active(&self) -> io::Result<Option<AssetHash>> {
        let pointer = self.root.join("active-v1");
        match fs::symlink_metadata(&pointer) {
            Err(e) if e.kind() == io::ErrorKind::NotFound => return Ok(None),
            Err(e) => return Err(e),
            Ok(_) => {}
        }
        let data = bounded_read(&pointer, 65)?;
        let s = std::str::from_utf8(&data).map_err(|_| invalid("invalid active root"))?;
        parse_id(
            s.strip_suffix('\n')
                .ok_or_else(|| invalid("invalid active root"))?,
        )
        .map(Some)
    }

    pub(crate) fn activate(
        &self,
        expected: Option<AssetHash>,
        next: AssetHash,
        verify: impl FnOnce() -> io::Result<()>,
    ) -> io::Result<()> {
        if !fs::symlink_metadata(&self.root)?.is_dir() {
            return Err(invalid("invalid Vault root"));
        }
        let lock = OpenOptions::new()
            .create(true)
            .truncate(false)
            .read(true)
            .write(true)
            .open(self.root.join(".promotion-lock-v1"))?;
        lock.lock()?;
        if self.active()? != expected {
            return Err(io::Error::new(
                io::ErrorKind::AlreadyExists,
                "active root changed; inspect and retry explicitly",
            ));
        }
        verify()?;
        let (tmp, mut stage) = make_stage(&self.root)?;
        let attempt = (|| {
            writeln!(stage, "{next}")?;
            stage.sync_all()?;
            fs::rename(&tmp, self.root.join("active-v1"))?;
            File::open(&self.root)?.sync_all()
        })();
        if attempt.is_err() {
            let _ = fs::remove_file(tmp);
        }
        attempt
    }

    pub fn read(&self, kind: Kind, digest: AssetHash) -> io::Result<Vec<u8>> {
        let path = self.root.join(kind.path());
        if !fs::symlink_metadata(&path)?.is_dir() {
            return Err(invalid("invalid Vault namespace"));
        }
        let out = bounded_read(&path.join(digest.to_hex()), MAX_OBJECT)?;
        if AssetHash::from_bytes(&out) != digest {
            return Err(invalid("Vault digest mismatch"));
        }
        Ok(out)
    }

    pub fn store(&self, kind: Kind, bytes: &[u8]) -> io::Result<AssetHash> {
        if bytes.is_empty() || bytes.len() as u64 > MAX_OBJECT {
            return Err(invalid("invalid Vault object size"));
        }
        let path = self.root.join(kind.path());
        fs::create_dir_all(&path)?;
        if !fs::symlink_metadata(&path)?.is_dir() {
            return Err(invalid("invalid Vault namespace"));
        }
        let digest = AssetHash::from_bytes(bytes);
        let destination = path.join(digest.to_hex());
        // Create privately, sync, then publish without overwriting an existing digest.
        let (tmp, mut stage) = make_stage(&path)?;
        let written = (|| {
            stage.write_all(bytes)?;
            stage.sync_all()?;
            match fs::hard_link(&tmp, &destination) {
                Ok(()) => {}
                Err(e) if e.kind() == io::ErrorKind::AlreadyExists => {}
                Err(e) => return Err(e),
            };
            if self.read(kind, digest)? != bytes {
                return Err(invalid("Vault object bytes differ"));
            }
            File::open(&path)?.sync_all()?;
            File::open(&self.root)?.sync_all()
        })();
        let cleanup = fs::remove_file(tmp);
        written?;
        cleanup?;
        Ok(digest)
    }
}
