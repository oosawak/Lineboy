"""Generate terrain from rustgames' inclusive JS RNG and original sprite art."""
import math

MASK = (1 << 32) - 1


class Rng:
    def __init__(self, seed):
        self.state = seed

    def integer(self, low, high):
        self.state = (self.state + 0x6D2B79F5) & MASK
        a = self.state
        t = ((a ^ (a >> 15)) * (1 | a)) & MASK
        t = ((t + (t ^ (t >> 7)) * (61 | t)) & MASK) ^ t
        return low + ((t ^ (t >> 14)) * (high - low + 1) >> 32)


def terrain(world):
    rng = Rng(world * 9999 + 42)
    x, y = 0, 432
    ground = []
    while x < 2048:
        width = rng.integer(32, 128)
        y = max(372, min(452, y + rng.integer(-16, 16)))
        ground.append((x, y, width))
        x += width
    platforms = [(rng.integer(32, 1952), rng.integer(252, 392),
                  rng.integer(48, 128)) for _ in range(16)]
    trees = []
    for x, y, w in ground[::3]:
        tx = x + rng.integer(4, max(w - 4, 5))
        trees.append((tx, y, rng.integer(32, 64), rng.integer(0, 2)))
    enemies = []
    for _ in range(8):
        x = rng.integer(280, 1984)
        y = next((y for sx, y, w in ground if sx <= x <= sx + w), 432)
        enemies.append((x, y))
    items = []
    for x, y, w in ground[::2]:
        for _ in range(rng.integer(1, 4)):
            items.append((x + rng.integer(4, max(w - 4, 5)), y - 10))
    return ground, platforms, trees, enemies, sorted(items)


def emit_structs(type_name, name, rows):
    print(f"static const {type_name} {name}[] = {{")
    for row in rows:
        print("    {" + ",".join(map(str, row)) + "},")
    print("};")


for world in range(5):
    g, p, t, e, i = terrain(world)
    for name, rows, kind in [("ground", g, "Surface"), ("platform", p, "Surface"),
                             ("tree", t, "Tree"), ("enemy", e, "Point"), ("item", i, "Point")]:
        emit_structs(kind, f"{name}{world}", rows)
    assert len(i) <= 64
    index = [sum(x < column * 64 for x, _ in i) for column in range(33)]
    print(f"static const unsigned char item_index{world}[] = {{" + ",".join(map(str,index)) + "};")

    # Only the platforms intersecting each eight-pixel strip need drawing.
    masks = [sum(1 << k for k, (x, _, w) in enumerate(p) if x <= mid < x+w)
             for mid in range(4, 2048, 8)]
    print(f"static const unsigned int platform_mask{world}[] = {{")
    for offset in range(0, len(masks), 16):
        print("    " + ",".join(map(str, masks[offset:offset+16])) + ",")
    print("};")

print("static const World worlds[] = {")
for world in range(5):
    print(f"    {{ground{world}, platform{world}, tree{world}, enemy{world}, item{world}, item_index{world}, platform_mask{world}, "
          f"N(ground{world}), N(tree{world}), N(item{world})}},")
print("};")


class Shape:
    def __init__(self):
        self.pixels = set()

    def line(self, a, b):
        x, y = a
        dx, dy = b[0] - x, b[1] - y
        steps = max(abs(dx), abs(dy), 1)
        for i in range(steps + 1):
            self.pixels.add((round(x + dx*i/steps), round(y + dy*i/steps)))

    def path(self, *points):
        for a, b in zip(points, points[1:]):
            self.line(a, b)

    def ellipse(self, x, y, rx, ry, a=0, b=math.tau):
        self.path(*[(round(x + rx*math.cos(a+(b-a)*i/48)),
                     round(y + ry*math.sin(a+(b-a)*i/48))) for i in range(49)])

    def tile(self, x=0, y=0):
        return [sum(128 >> k for k in range(8) if (x+offset+k, y+row) in self.pixels)
                for offset in [0, 8] for row in range(16)]


patterns = []
for facing in [1, -1]:
    for leg in [0, 1]:
        s = Shape()
        s.path((6,2),(10,2),(10,6),(6,6),(6,2))
        s.path((8,6),(8,11),(5-leg,14))
        s.path((8,11),(11+leg,14))
        s.path((4,10),(8,8),(12,9))
        s.pixels.add((8+facing,4))
        patterns.append(s.tile())
s = Shape()
s.path((1,13),(1,8),(5,5),(10,5),(14,8),(14,13),(11,10),(8,14),(5,10),(1,13))
s.line((5,8),(6,8)); s.line((9,8),(10,8))
patterns.append(s.tile())
s = Shape()
s.path((7,3),(9,7),(13,8),(9,9),(7,13),(6,9),(2,8),(6,7),(7,3))
patterns.append(s.tile())
s = Shape()
s.path((2,15),(2,1),(13,1),(13,15),(2,15))
s.path((5,10),(8,7),(11,10)); s.line((8,3),(8,12))
patterns.append(s.tile())
s = Shape()
s.path((5,9),(5,5),(9,5),(9,9),(5,9))
patterns.append(s.tile())
s = Shape()
s.path((4,7),(7,4),(10,7),(7,10),(4,7))
patterns.append(s.tile())

for world in range(5):
    s = Shape()
    if world == 0:
        s.ellipse(16,8,7,6); s.ellipse(8,10,6,4); s.ellipse(24,10,6,4)
        s.path((11,13),(10,25),(7,30),(14,28),(18,28),(24,30),(21,25),(20,13))
        s.path((11,20),(6,16),(2,16)); s.path((21,20),(25,16),(29,16))
        s.line((12,18),(14,18)); s.line((17,18),(19,18)); s.line((14,23),(18,23))
    elif world == 1:
        s.ellipse(15,15,9,9); s.ellipse(15,15,7,7)
        for i in range(12):
            angle = math.tau*i/12
            p = lambda r: (round(15+r*math.cos(angle)), round(15+r*math.sin(angle)))
            s.line(p(11), p(15 if i % 2 == 0 else 13))
        s.path((10,13),(13,15),(17,15),(21,13))
        s.path((11,19),(14,17),(17,19),(20,17))
    elif world == 2:
        s.ellipse(15,15,15,13); s.ellipse(15,15,12,10)
        s.ellipse(15,15,5,5); s.line((3,15),(27,15)); s.line((15,5),(15,25))
        for x,y in [(7,9),(23,9),(7,21),(23,21)]:
            s.path((x-1,y-1),(x+1,y-1),(x+1,y+1),(x-1,y+1),(x-1,y-1))
    elif world == 3:
        s.ellipse(15,14,10,11,math.pi,math.tau)
        s.path((5,14),(5,23),(2,21),(5,26),(9,28),(12,24),(16,27),(20,24),(23,28),(28,24),(30,21),(25,23),(25,14))
        for x in [11,19]:
            s.ellipse(x,14,2,3)
        s.ellipse(15,21,2,2)
    else:
        s.path((2,17),(5,11),(11,11),(13,7),(16,10),(21,10),(24,13),(30,14),(28,20),(22,21),(17,19),(13,22),(7,22),(3,25),(2,17))
        s.path((9,12),(6,3),(12,6),(17,3),(15,10))
        s.path((4,24),(6,29),(11,27),(14,30),(17,25),(20,26),(22,21))
        s.line((20,14),(23,15)); s.path((24,18),(28,17),(30,19))
    for y in [0, 16]:
        for x in [0, 16]:
            patterns.append(s.tile(x,y))

print("static const unsigned char patterns[][32] = {")
for pat in patterns:
    print("    {" + ",".join(map(str, pat)) + "},")
print("};")
