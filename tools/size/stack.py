import re, sys, collections
def load(path):
    fr, calls, ind = {}, collections.defaultdict(set), collections.Counter()
    f = None
    for l in open(path):
        m = re.match(r'^[0-9a-f]+ <([^>]+)>:', l)
        if m: f = m.group(1); fr[f] = 0; continue
        if not f: continue
        p = l.rstrip('\n').split('\t')
        if len(p) < 3: continue
        op, arg = p[2].split()[0] if p[2].split() else '', '\t'.join(p[2:])
        op = p[2].strip(); arg = p[3] if len(p) > 3 else ''
        if op.startswith(('push', 'stmdb')) and (op.startswith('push') or arg.startswith('sp!')):
            n = 0
            for r in re.search(r'\{(.*)\}', arg).group(1).split(','):
                r = r.strip()
                if '-' in r:
                    a, b = r.split('-'); n += int(b[1:]) - int(a[1:]) + 1
                else: n += 1
            fr[f] += 4*n
        elif op in ('sub', 'subw', 'sub.w') and arg.startswith('sp,'):
            m = re.search(r'#(\d+)', arg); fr[f] += int(m.group(1)) if m else 0
        elif op in ('str.w', 'strd') and 'sp, #-' in arg and arg.rstrip().endswith('!'):
            fr[f] += int(re.search(r'#-(\d+)', arg).group(1))
        m = re.search(r'<([^>+]+)>', arg)
        if op.startswith('b') and m and m.group(1) != f and not op.startswith('blx'):
            calls[f].add(m.group(1))
        if op.startswith('blx') or (op == 'bx' and not arg.startswith('lr')): ind[f] += 1
    return fr, calls, ind
def base(n): return re.sub(r'\.(constprop|isra|part|lto_priv)\.\d+(\.\d+)?', '', n)
def solve(path, extra):
    fr, calls, ind = load(path)
    by = collections.defaultdict(list)
    for f in fr: by[base(f)].append(f)
    for a, bs in extra.items():
        for x in by.get(a, []):
            for b in bs: calls[x].update(by.get(b, []))
    memo = {}
    def depth(f, seen=()):
        if f in seen: return (0, ('*recursion*' + f,))
        if f in memo: return memo[f]
        best = (0, ())
        for c in calls[f]:
            if c in fr:
                d = depth(c, seen + (f,))
                if d[0] > best[0]: best = d
        r = (fr[f] + best[0], ((f, fr[f]),) + best[1])
        if not seen or True: memo[f] = r
        return r
    return fr, calls, ind, by, depth
if __name__ == '__main__':
    exec(open(sys.argv[2]).read())
    fr, calls, ind, by, depth = solve(sys.argv[1], EXTRA)
    print("indirect callers:", sorted(base(f) for f in ind if f in fr))
    for r in ROOTS:
        for f in by.get(r, ['?']):
            if f == '?': print(r, 'inlined or absent'); continue
            d, p = depth(f)
            print(d, ' > '.join('%s:%d' % x if isinstance(x, tuple) else x for x in p))
    g = lambda n: max([depth(f)[0] for f in by.get(n, [])] or [0])
    s = lambda n: max([fr[f] for f in by.get(n, [])] or [0])
    call = s('F_call_cancellable') + s('call_cancellable_fn')
    top = s('EXC_reset') + call + s('floppy_main')
    print("mounted:", top + call + g('run_floppy'))
    if s('host_run_empty') or s('menu_wait_button') > 40:
        for path in (('eject_menu','menu_wait_button'), ('eject_menu','image_paste','confirm','menu_wait_button'), ('display_error','menu_wait_button'), ()):
            b = top if path else s('EXC_reset') + s('handle_errors')
            print("empty via", path or 'handle_errors', b + sum(map(s, path)) + s('host_run_empty') + call + g('run_floppy'))
    print("menus:", top - s('floppy_main') + g('floppy_main'))
