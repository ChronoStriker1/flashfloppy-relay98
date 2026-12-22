import re, sys
tree, img, cfg = sys.argv[1], open(sys.argv[2]).read(), open(sys.argv[3]).read()
names = re.findall(r'^const struct image_handler (\w+)_image_handler = \{\s*\.open = (\w+)', img, re.M)
fns = sorted({f for _, f in names})
cfg = re.sub(r'^#include.*$', '', cfg[:cfg.index('/*\n * Local variables')], flags=re.M).replace('int get_next_opt(', 'static int get_next_opt(')
img = re.sub(r'^#include.*$', '', img[:img.rindex('/*\n * Local variables')], flags=re.M)
for a, b in (('(void *)((uint32_t)p&~3)', '(void *)((uintptr_t)p&~3)'), ('((len|(uint32_t)p)&3)', '((len|(uintptr_t)p)&3)')):
    assert a in img, a
    img = img.replace(a, b)
head = ('struct opt { const char *name; };\n#define opts opts342\n'
        'struct opts { FIL *file; const struct opt *opts; char *arg; int argmax; };\n'
        '#define get_next_opt get_next_opt342\n#define isvalid isvalid342\n#define RAW_TRK_HEAD(h) ((h)+1)\n')
head += ''.join('#define %s %s342\n' % (f, f) for f in fns)
tail = ''.join('#undef %s\n' % f for f in fns)
tail += ''.join('const struct image_handler *%s(struct image *im) { return %s342(im) ? &%s_image_handler : NULL; }\n' % (f, f, n) for n, f in names)
tail += 'const struct image_handler *pc98d88_open(struct image *im) { return NULL; }\n'
open(tree + '/src/image/img.c', 'w').write(head + cfg + img + tail)
p = tree + '/inc/floppy.h'
s = open(p).read()
assert s.count('struct image_handler {\n') == 1
open(p, 'w').write(s.replace('struct image_handler {\n', 'struct image_handler {\n    bool_t (*open)(struct image *im);\n'))
p = tree + '/tests/Makefile'
s = open(p).read()
open(p, 'w').write(s.replace(' test_d88.c ', ' '))
