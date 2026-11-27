// Lines normally omit the separator. A bare final line gets an internal LF
// marker, which cannot occur inside any other token returned by split().
function linesOf(text) {
  if (text.length === 0) return [];
  const lines = text.split('\n');
  const last = lines.length - 1;
  if (lines[last] === '') lines.pop();
  else lines[last] += '\n';
  return lines;
}

// A short fingerprint selects the table slot. Line equality still compares
// the whole string, including any unpaired UTF-16 code units.
function slotHash(line) {
  const n = line.length;
  if (n === 0) return 0;
  const end = n - 1;
  let hash = Math.imul(n, 0x9e3779b1);
  hash ^= Math.imul(line.charCodeAt(0) | (line.charCodeAt(end) << 16), 0x85ebca77);
  hash ^= Math.imul(line.charCodeAt(end >>> 2) | (line.charCodeAt(end >>> 1) << 16), 0xc2b2ae3d);
  hash ^= Math.imul(line.charCodeAt((3 * end) >>> 2) | (line.charCodeAt(end > 4 ? end-4 : end) << 16), 0x27d4eb2f);
  return (hash ^ (hash >>> 16)) >>> 0;
}

function indexLines(old, fresh, lo, endOld, endNew) {
  let capacity = 8;
  while (capacity < 2 * (endOld - lo)) capacity *= 2;
  const table = new Int32Array(capacity);
  const mask = capacity - 1;
  const a = new Int32Array(old.length), b = new Int32Array(fresh.length);
  const duplicated = new Uint8Array(old.length + 1);
  const newPosition = new Int32Array(old.length + 1);
  function find(line) {
    let slot = slotHash(line) & mask;
    for (let probe = 0; probe < 32; probe++) {
      const id = table[slot];
      if (!id || old[id-1] === line) return slot;
      slot = (slot + 1) & mask;
    }
    return -1;
  }
  for (let i = lo; i < endOld; i++) {
    const slot = find(old[i]);
    if (slot < 0) return indexWithMap(old, fresh, lo, endOld, endNew);
    let id = table[slot];
    if (id) duplicated[id] = 1;
    else table[slot] = id = i + 1;
    a[i] = id;
  }
  let hasMatch = false;
  for (let j = lo; j < endNew; j++) {
    const slot = find(fresh[j]);
    if (slot < 0) return indexWithMap(old, fresh, lo, endOld, endNew);
    const id = table[slot];
    b[j] = id;
    if (id) {
      hasMatch = true;
      newPosition[id] = newPosition[id] ? -1 : j + 1;
    }
  }
  return { a, b, duplicated, newPosition, hasMatch };
}

function indexWithMap(old, fresh, lo, endOld, endNew) {
  const a = new Int32Array(old.length);
  const b = new Int32Array(fresh.length);
  const duplicated = new Uint8Array(old.length + 1);
  const newPosition = new Int32Array(old.length + 1);
  const ids = new Map();
  for (let i = lo; i < endOld; i++) {
    let id = ids.get(old[i]);
    if (id === undefined) {
      id = i + 1;
      ids.set(old[i], id);
    } else {
      duplicated[id] = 1;
    }
    a[i] = id;
  }
  let hasMatch = false;
  for (let j = lo; j < endNew; j++) {
    const id = ids.get(fresh[j]);
    if (id !== undefined) {
      hasMatch = true;
      b[j] = id;
      newPosition[id] = newPosition[id] === 0 ? j + 1 : -1;
    }
  }
  return { a, b, duplicated, newPosition, hasMatch };
}

// First choose an increasing subsequence of tokens appearing once on both sides.
// This is only a candidate alignment; moved lines can make some candidates unsafe.
function orderedCandidates(index, lo, endOld, endNew) {
  const capacity = endOld - lo;
  const tails = new Int32Array(capacity);
  const predecessor = new Int32Array(capacity);
  let length = 0;
  for (let i = lo; i < endOld; i++) {
    const id = i + 1, y = index.newPosition[id];
    if (index.duplicated[id] || y <= 0) continue;
    let slot = length;
    if (length && index.newPosition[tails[length - 1] + 1] >= y) {
      let left = 0, right = length;
      while (left < right) {
        const mid = (left + right) >>> 1;
        if (index.newPosition[tails[mid] + 1] < y) left = mid + 1;
        else right = mid;
      }
      slot = left;
    }
    predecessor[i - lo] = slot ? tails[slot - 1] : -1;
    tails[slot] = i;
    if (slot === length) length++;
  }
  const xs = new Int32Array(length + 2), ys = new Int32Array(length + 2);
  xs[0] = ys[0] = lo - 1;
  xs[length + 1] = endOld;
  ys[length + 1] = endNew;
  let current = length ? tails[length - 1] : -1;
  for (let t = length; t > 0; t--) {
    xs[t] = current;
    ys[t] = index.newPosition[current + 1] - 1;
    current = predecessor[current - lo];
  }
  return { xs, ys, length };
}

// For skipped candidates i..j (k in all), the gaps i-1..j may be rearranged.
// Each skipped token is unique and can contribute no match. Relative to the
// explicitly matched gap prefixes and suffixes, their combined improvement is
// bounded by the number of spare old lines AND by the number of spare new lines.
// If either bound is < k for every skipped interval containing t, all longest
// common subsequences retain t. Range prefix minima and suffix maxima check
// every interval containing each t in linear time.
function mandatoryCuts(a, b, xs, ys, length) {
  const oldSum = new Int32Array(length + 2), newSum = new Int32Array(length + 2);
  for (let g = 0; g <= length; g++) {
    const x = xs[g] + 1, y = ys[g] + 1;
    const na = xs[g + 1] - x, nb = ys[g + 1] - y;
    const span = Math.min(na, nb);
    let front = 0, back = 0;
    while (front < span && a[x+front] === b[y+front]) front++;
    while (back < span-front && a[x+na-1-back] === b[y+nb-1-back]) back++;
    const matched = front + back;
    oldSum[g+1] = oldSum[g] + na - matched - 1;
    newSum[g+1] = newSum[g] + nb - matched - 1;
  }
  const minOld = new Int32Array(length+1), minNew = new Int32Array(length+1);
  for (let t = 1; t <= length; t++) {
    minOld[t] = Math.min(minOld[t-1], oldSum[t-1]);
    minNew[t] = Math.min(minNew[t-1], newSum[t-1]);
  }
  const forced = new Uint8Array(length + 2);
  let rightOld = oldSum[length+1], rightNew = newSum[length+1];
  for (let t = length; t > 0; t--) {
    rightOld = Math.max(rightOld, oldSum[t+1]);
    rightNew = Math.max(rightNew, newSum[t+1]);
    if (1 + rightOld < minOld[t] || 1 + rightNew < minNew[t]) forced[t] = 1;
  }
  forced[length+1] = 1;
  return forced;
}

// Old-only and new-only lines can never be matched. If the two remaining
// sequences are identical, an alignment can retain every eligible occurrence.
// Every longest alignment must then pair these occurrences in order, including
// repetitions. The intervening gaps are pure deletions and insertions.
function changesAroundSharedLines(index, lo, oldEnd, newEnd) {
  const { a, b, newPosition } = index;
  const changes = [];
  let x = lo, y = lo;
  while (x < oldEnd || y < newEnd) {
    const startX = x, startY = y;
    while (x < oldEnd && newPosition[a[x]] === 0) x++;
    while (y < newEnd && b[y] === 0) y++;
    if (x !== startX || y !== startY) {
      changes.push({ x: startX, y: startY, removed: x - startX, added: y - startY });
    }
    if (x === oldEnd || y === newEnd) return x === oldEnd && y === newEnd ? changes : null;
    if (a[x] !== b[y]) return null;
    x++;
    y++;
  }
  return changes;
}

function lineCount(text) {
  if (!text.length) return 0;
  let count = text.charCodeAt(text.length - 1) === 10 ? 0 : 1;
  for (let at = text.indexOf('\n'); at >= 0; at = text.indexOf('\n', at + 1)) count++;
  return count;
}

function mergeChange(changes, x, y, removed, added) {
  const last = changes[changes.length-1];
  if (last && last.x + last.removed === x && last.y + last.added === y) {
    last.removed += removed;
    last.added += added;
  } else {
    changes.push({ x, y, removed, added });
  }
}

function alignGap(a, b, x, y, endOld, endNew, changes) {
  while (x < endOld && y < endNew && a[x] === b[y]) { x++; y++; }
  const n = endOld-x, m = endNew-y;
  if (!n || !m) {
    if (n || m) mergeChange(changes, x, y, n, m);
    return;
  }
  // A large all-replacement gap can have quadratic edit distance work despite
  // having no matching pair. Certify that case directly.
  if (n + m > 1000) {
    const available = new Set(a.subarray(x, endOld));
    let overlap = false;
    for (let j = y; j < endNew && !overlap; j++) overlap = available.has(b[j]);
    if (!overlap) { mergeChange(changes, x, y, n, m); return; }
  }
  // Row d is keyed by the number of deletions e; diagonal k = 2e - d.
  // Endpoints count consumed lines. From equal post-edit endpoints use deletion.
  const rows = [Int32Array.of(0)];
  let depth = 0, slot = 0;
  search: for (let d = 1; d <= n+m; d++) {
    const prev = rows[d-1], row = new Int32Array(d+1);
    for (let e = 0; e <= d; e++) {
      const k = 2*e-d;
      const del = e && prev[e-1] >= 0 && prev[e-1] < n ? prev[e-1]+1 : -1;
      const ins = e < d && prev[e] >= 0 && prev[e] - k - 1 < m ? prev[e] : -1;
      let xx = Math.max(del,ins);
      if (xx < 0) { row[e] = -1; continue; }
      let yy = xx-k;
      while (xx < n && yy < m && a[x+xx] === b[y+yy]) { xx++; yy++; }
      row[e] = xx;
      if (xx === n && yy === m) { depth = d; slot = e; break search; }
    }
    rows.push(row);
  }
  const edits = [];
  for (let d = depth; d > 0; d--) {
    const prev = rows[d-1], k = 2*slot-d;
    const del = slot && prev[slot-1] >= 0 && prev[slot-1] < n ? prev[slot-1]+1 : -1;
    const ins = slot < d && prev[slot] >= 0 && prev[slot] - k - 1 < m ? prev[slot] : -1;
    if (del >= ins) {
      edits.push([x+del-1, y+del-k, 1, 0]); slot--;
    } else {
      edits.push([x+ins, y+ins-k-1, 0, 1]);
    }
  }
  for (let i = edits.length-1; i >= 0; i--) mergeChange(changes, ...edits[i]);
}

function emitPatch(old, fresh, changes) {
  const n = old.length, m = fresh.length;
  const pieces = [];
  let hunks = 0, deleted = 0, inserted = 0;
  function write(op, value) {
    if (value.endsWith('\n')) pieces.push(op, value, '%\n');
    else pieces.push(op, value, '\n');
  }
  for (let i = 0; i < changes.length;) {
    let end = i;
    while (end+1 < changes.length &&
      changes[end+1].x - changes[end].x - changes[end].removed <= 6) end++;
    const first = changes[i], last = changes[end];
    const before = Math.min(3,first.x), after = Math.min(3,n-last.x-last.removed);
    const oldStart = first.x-before, newStart = first.y-before;
    const oldEnd = last.x+last.removed+after, newEnd = last.y+last.added+after;
    pieces.push('@ '+(oldStart+1)+' '+(oldEnd-oldStart)+' '+(newStart+1)+' '+(newEnd-newStart)+'\n');
    let cursor = oldStart;
    for (; i <= end; i++) {
      const change = changes[i];
      for (;cursor < change.x; cursor++) write('=',old[cursor]);
      for (let j = 0; j < change.removed; j++) write('-',old[cursor+j]);
      for (let j = 0; j < change.added; j++) write('+',fresh[change.y+j]);
      cursor += change.removed;
      deleted += change.removed; inserted += change.added;
    }
    for (; cursor < oldEnd; cursor++) write('=',old[cursor]);
    hunks++;
  }
  return 'makefun-diff/1 old='+n+' new='+m+' hunks='+hunks+' deleted='+deleted+' inserted='+inserted+'\n'+pieces.join('');
}

export function run(input) {
  if (typeof input?.old !== 'string' || typeof input?.new !== 'string') {
    throw new TypeError('Expected an old text and a new text.');
  }
  if (input.old === input.new) {
    const n = lineCount(input.old);
    return 'makefun-diff/1 old='+n+' new='+n+' hunks=0 deleted=0 inserted=0\n';
  }
  const old = linesOf(input.old), fresh = linesOf(input.new);
  let lo = 0, endOld = old.length, endNew = fresh.length;
  while (lo < endOld && lo < endNew && old[lo] === fresh[lo]) lo++;
  // The specification trims the common suffix once on the complete pair.
  while (lo < endOld && lo < endNew && old[endOld-1] === fresh[endNew-1]) { endOld--; endNew--; }
  const changes = [];
  if (lo === endOld || lo === endNew) {
    if (lo !== endOld || lo !== endNew) mergeChange(changes,lo,lo,endOld-lo,endNew-lo);
  } else {
    const index = indexLines(old,fresh,lo,endOld,endNew);
    if (!index.hasMatch) mergeChange(changes,lo,lo,endOld-lo,endNew-lo);
    else {
      const sharedChanges = changesAroundSharedLines(index, lo, endOld, endNew);
      if (sharedChanges !== null) return emitPatch(old, fresh, sharedChanges);
      const { xs, ys, length } = orderedCandidates(index,lo,endOld,endNew);
      const forced = mandatoryCuts(index.a,index.b,xs,ys,length);
      let x = lo, y = lo;
      for (let t = 1; t <= length+1; t++) if (forced[t]) {
        if (x !== xs[t] || y !== ys[t]) alignGap(index.a,index.b,x,y,xs[t],ys[t],changes);
        x = xs[t]+1; y = ys[t]+1;
      }
    }
  }
  return emitPatch(old, fresh, changes);
}

