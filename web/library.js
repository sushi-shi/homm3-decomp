/*
 * The browser build's side of the page (docs/porting.md): the installed
 * game as the read-only folder /game, the program's calls that wait for
 * its pieces, and the end of the program.
 *
 * The installed game is about a gigabyte (VIDEO.VID alone is 600 MB) and
 * stays where it is: in the folder the player chose, or on the server
 * that offers the page. A file of /game is read in pieces of CHUNK bytes,
 * fetched when the game first reads them and kept in memory, outside the
 * program's heap, up to BUDGET bytes; the pieces read longest ago go
 * first. A read that follows the last one also fetches the next pieces
 * ahead of time, for the movies and the music.
 *
 *     source (File or URL)   |....|....|....|....|....|....|  CHUNK each
 *     kept in memory              ####      ####  ####         <= BUDGET
 *     a read of the game            [=======]                  waits for
 *                                                              the missing
 *                                                              pieces
 *
 * The file system's own read is synchronous and only copies out of the
 * kept pieces. Before it, the program asks homm3_data_missing, and if
 * something is missing waits in homm3_data_fetch, which Asyncify lets
 * return to the browser while the pieces arrive (src/Platform/Web).
 *
 * A file of the mount is { path, size, mtime, read(offset, length) },
 * where read returns a promise of the bytes. The page builds them from
 * the player's folder or from the packaged data's index.
 */
addToLibrary({
  $H3DATA__deps: ['$FS'],
  $H3DATA__postset: 'Module["H3DATA"] = H3DATA;',
  $H3DATA: {
    CHUNK: 256 * 1024,
    BUDGET: 96 * 1024 * 1024,
    AHEAD: 4,
    DIR_MODE: {{{ cDefs.S_IFDIR | 0o555 }}},
    FILE_MODE: {{{ cDefs.S_IFREG | 0o444 }}},
    // Pieces by "file:index", in the order of their last use.
    pieces: new Map(),
    kept: 0,
    // Pieces on their way, by the same key.
    coming: new Map(),
    // The pieces of the read in progress, which are never let go.
    pinned: new Set(),
    files: [],
    // What the page shows while the game waits for its data.
    fetched: 0,
    waits: 0,

    mount(mount) {
      var root = H3DATA.createNode(null, '/', H3DATA.DIR_MODE, 0);
      var folders = new Map([['', root]]);
      var folder = (path) => {
        if (folders.has(path)) return folders.get(path);
        var slash = path.lastIndexOf('/');
        var parent = folder(slash < 0 ? '' : path.slice(0, slash));
        var node = H3DATA.createNode(parent, path.slice(slash + 1), H3DATA.DIR_MODE, 0);
        folders.set(path, node);
        return node;
      };
      for (var file of mount.opts.files) {
        var slash = file.path.lastIndexOf('/');
        var parent = folder(slash < 0 ? '' : file.path.slice(0, slash));
        var node = H3DATA.createNode(parent, file.path.slice(slash + 1), H3DATA.FILE_MODE, 0);
        node.h3file = H3DATA.files.length;
        node.size = file.size;
        node.atime = node.mtime = node.ctime = file.mtime || Date.now();
        H3DATA.files.push({ source: file, lastPiece: -2, fetched: 0 });
      }
      return root;
    },

    createNode(parent, name, mode, dev) {
      var node = FS.createNode(parent, name, mode, dev);
      node.node_ops = H3DATA.node_ops;
      node.stream_ops = H3DATA.stream_ops;
      node.atime = node.mtime = node.ctime = Date.now();
      node.size = 4096;
      node.contents = {};
      if (parent) parent.contents[name] = node;
      return node;
    },

    node_ops: {
      getattr(node) {
        return {
          dev: 1, ino: node.id, mode: node.mode, nlink: 1, uid: 0, gid: 0, rdev: 0,
          size: node.size,
          atime: new Date(node.atime), mtime: new Date(node.mtime), ctime: new Date(node.ctime),
          blksize: 4096, blocks: Math.ceil(node.size / 4096),
        };
      },
      setattr(node, attr) {
        throw new FS.ErrnoError({{{ cDefs.EROFS }}});
      },
      lookup(parent, name) {
        throw new FS.ErrnoError({{{ cDefs.ENOENT }}});
      },
      mknod(parent, name, mode, dev) {
        throw new FS.ErrnoError({{{ cDefs.EROFS }}});
      },
      rename(oldNode, newDir, newName) {
        throw new FS.ErrnoError({{{ cDefs.EROFS }}});
      },
      unlink(parent, name) {
        throw new FS.ErrnoError({{{ cDefs.EROFS }}});
      },
      rmdir(parent, name) {
        throw new FS.ErrnoError({{{ cDefs.EROFS }}});
      },
      readdir(node) {
        return ['.', '..', ...Object.keys(node.contents)];
      },
      symlink(parent, newName, oldPath) {
        throw new FS.ErrnoError({{{ cDefs.EROFS }}});
      },
    },

    stream_ops: {
      read(stream, buffer, offset, length, position) {
        var node = stream.node;
        if (position >= node.size) return 0;
        var end = Math.min(node.size, position + length);
        var at = position;
        while (at < end) {
          var index = Math.floor(at / H3DATA.CHUNK);
          var piece = H3DATA.pieces.get(node.h3file + ':' + index);
          if (!piece) {
            // homm3_data_fetch should have brought it.
            err(`/game: ${H3DATA.files[node.h3file].source.path} read at ${at} before it arrived`);
            throw new FS.ErrnoError({{{ cDefs.EIO }}});
          }
          var from = at - index * H3DATA.CHUNK;
          var count = Math.min(piece.length - from, end - at);
          buffer.set(piece.subarray(from, from + count), offset + (at - position));
          at += count;
        }
        return end - position;
      },
      write(stream, buffer, offset, length, position) {
        throw new FS.ErrnoError({{{ cDefs.EBADF }}});
      },
      llseek(stream, offset, whence) {
        var position = offset;
        if (whence === {{{ cDefs.SEEK_CUR }}}) position += stream.position;
        else if (whence === {{{ cDefs.SEEK_END }}} && FS.isFile(stream.node.mode)) position += stream.node.size;
        if (position < 0) throw new FS.ErrnoError({{{ cDefs.EINVAL }}});
        return position;
      },
    },

    // The pieces [first, last] of a read of length bytes at position of
    // the stream behind descriptor, or null when it is not one of /game.
    span(descriptor, position, length) {
      var stream = FS.getStream(descriptor);
      if (!stream || stream.node.h3file === undefined) return null;
      if (position < 0) position = stream.position;
      var size = stream.node.size;
      if (position >= size || length <= 0) return null;
      var end = Math.min(size, position + length);
      return {
        file: stream.node.h3file,
        first: Math.floor(position / H3DATA.CHUNK),
        last: Math.floor((end - 1) / H3DATA.CHUNK),
      };
    },

    missing(descriptor, position, length) {
      H3DATA.pinned.clear();
      var span = H3DATA.span(descriptor, position, length);
      if (!span) return 0;
      var absent = false;
      for (var index = span.first; index <= span.last; index++) {
        var key = span.file + ':' + index;
        var piece = H3DATA.pieces.get(key);
        H3DATA.pinned.add(key);
        if (piece) {
          // The newest use goes last.
          H3DATA.pieces.delete(key);
          H3DATA.pieces.set(key, piece);
        } else {
          absent = true;
        }
      }
      if (!absent) H3DATA.ahead(span);
      return absent ? 1 : 0;
    },

    // Fetches piece index of file once, however many reads want it.
    piece(file, index) {
      var key = file + ':' + index;
      if (H3DATA.pieces.has(key)) return Promise.resolve();
      if (H3DATA.coming.has(key)) return H3DATA.coming.get(key);
      var source = H3DATA.files[file].source;
      var start = index * H3DATA.CHUNK;
      var length = Math.min(H3DATA.CHUNK, source.size - start);
      var promise = Promise.resolve(source.read(start, length)).then((bytes) => {
        var piece = bytes instanceof Uint8Array ? bytes : new Uint8Array(bytes);
        if (piece.length !== length) {
          throw new Error(`${source.path}: ${piece.length} bytes at ${start}, not ${length}`);
        }
        H3DATA.coming.delete(key);
        H3DATA.pieces.set(key, piece);
        H3DATA.kept += piece.length;
        H3DATA.fetched += piece.length;
        H3DATA.files[file].fetched += piece.length;
        H3DATA.trim();
      }, (error) => {
        H3DATA.coming.delete(key);
        throw error;
      });
      H3DATA.coming.set(key, promise);
      return promise;
    },

    // Lets go of the pieces used longest ago, but not those of the read
    // in progress.
    trim() {
      for (var [key, piece] of H3DATA.pieces) {
        if (H3DATA.kept <= H3DATA.BUDGET) break;
        if (H3DATA.pinned.has(key)) continue;
        H3DATA.pieces.delete(key);
        H3DATA.kept -= piece.length;
      }
    },

    // A read that follows the file's last one is probably a stream: ask
    // for the next pieces now, without waiting for them.
    ahead(span) {
      var file = H3DATA.files[span.file];
      var sequential = span.first === file.lastPiece || span.first === file.lastPiece + 1;
      file.lastPiece = span.last;
      if (!sequential) return;
      var pieces = Math.ceil(file.source.size / H3DATA.CHUNK);
      for (var index = span.last + 1; index <= span.last + H3DATA.AHEAD && index < pieces; index++) {
        H3DATA.piece(span.file, index).catch((error) => err(`/game: ${error}`));
      }
    },

    async fetch(descriptor, position, length) {
      var span = H3DATA.span(descriptor, position, length);
      if (!span) return;
      H3DATA.waits++;
      var wanted = [];
      for (var index = span.first; index <= span.last; index++) {
        H3DATA.pinned.add(span.file + ':' + index);
        wanted.push(H3DATA.piece(span.file, index));
      }
      H3DATA.ahead(span);
      try {
        await Promise.all(wanted);
      } finally {
        H3DATA.waits--;
      }
    },
  },

  /*
   * The player's folder, /user, is Emscripten's IDBFS: files in memory with a
   * copy in the browser's IndexedDB. The game and its editors can be open at
   * once, each with files of its own in memory over the one copy. IDBFS would
   * make the copy like the files of the page that saves, and so delete what
   * another page saved since. Here both are compared with what they last had in
   * common, and a change on either side goes to the other:
   *
   *     page      last      copy
   *     Gem 2  <- Gem 1  =  Gem 1     Gem 2 is written to the copy
   *     Gem 1  =  Gem 1  -> (none)    Gem is deleted in the page
   *     (none) =  (none) -> Yog 1     Yog 1 is read into the page
   *     Gem 2  <- Gem 1  -> Gem 3     the later of the two stays
   *
   * Files are told apart by their time.
   */
  $H3USER__deps: ['$FS', '$IDBFS'],
  $H3USER__postset: 'IDBFS.syncfs = H3USER.sync;',
  $H3USER: {
    sync(mount, populate, done) {
      IDBFS.getDB(mount.mountpoint, (error, db) => {
        if (error) return H3USER.fail(error, done);
        // One transaction, so that no other page writes in between.
        var transaction = db.transaction([IDBFS.DB_STORE_NAME], 'readwrite');
        var store = transaction.objectStore(IDBFS.DB_STORE_NAME);
        var last = mount.h3last || new Map();
        var copy = new Map();
        transaction.oncomplete = () => {
          mount.h3last = copy;
          done(null);
        };
        transaction.onabort = () => H3USER.fail(transaction.error, done);
        store.index('timestamp').openKeyCursor().onsuccess = (event) => {
          var cursor = event.target.result;
          if (cursor) {
            copy.set(cursor.primaryKey, cursor.key.getTime());
            cursor.continue();
          } else {
            H3USER.exchange(H3USER.files(mount), last, copy, store);
          }
        };
      });
    },

    // The page's files and folders, { path: time }.
    files(mount) {
      var files = new Map();
      IDBFS.getLocalSet(mount, (error, { entries }) => {
        for (var path in entries) files.set(path, entries[path].timestamp.getTime());
      });
      return files;
    },

    // Afterwards copy has the times that both sides have.
    exchange(page, last, copy, store) {
      var check = (error) => {
        if (error) throw error;
      };
      var paths = [...new Set([...page.keys(), ...copy.keys()])].sort();
      var deleted = [];
      for (let path of paths) {
        var ours = page.get(path);
        var theirs = copy.get(path);
        if (ours === theirs) continue;
        var before = last.get(path);
        var isOurs = theirs === before || (ours !== before && ours !== undefined && !(theirs > ours));
        if (isOurs && ours === undefined) {
          store.delete(path);
          copy.delete(path);
        } else if (isOurs) {
          IDBFS.loadLocalEntry(path, (error, entry) => {
            check(error);
            store.put(entry, path);
          });
          copy.set(path, ours);
        } else if (theirs === undefined) {
          deleted.push(path);
        } else {
          store.get(path).onsuccess = (event) => IDBFS.storeLocalEntry(path, event.target.result, check);
        }
      }
      // What is in a folder goes before it. One with something new in it stays.
      for (var path of deleted.reverse()) IDBFS.removeLocalEntry(path, () => {});
    },

    fail(error, done) {
      err(`/user: ${error}`);
      Module['homm3NotKept']?.(error);
      done(error);
    },
  },

  homm3_data_missing__deps: ['$H3DATA'],
  homm3_data_missing: (descriptor, position, length) => H3DATA.missing(descriptor, position, length),

  homm3_data_fetch__deps: ['$H3DATA', '$Asyncify'],
  homm3_data_fetch__async: true,
  homm3_data_fetch: (descriptor, position, length) => Asyncify.handleAsync(async () => {
    try {
      await H3DATA.fetch(descriptor, position, length);
    } catch (error) {
      // The read then fails with EIO, as a damaged disc would.
      err(`/game: ${error}`);
    }
  }),

  homm3_exited: (status) => {
    Module['homm3Exited']?.(status);
  },
});
