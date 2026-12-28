"""Bake the desktop startup artwork at half resolution for classic Amigas."""
from math import atan2, sqrt

WIDTH, HEIGHT = 225, 360


def title_rgb():
    # Same opposing light trails as platform/sdl3/startup.c. Baking avoids
    # hundreds of thousands of software floating-point operations at startup.
    result = bytearray()
    seed = 193
    for y in range(HEIGHT):
        for x in range(WIDTH):
            u, v = x * 2 - 225, y * 2 - 261
            radius = sqrt(u*u + v*v)
            angle = atan2(v, u) + 3.141593
            blue = gold = white = 0
            for i in range(2):
                a = angle - .62 - i * 3.141593
                if a < 0:
                    a += 6.283186
                d = radius - 91 + 12 * a
                tail = max(0, 1 - a / 3.1) * min(1, a * 5)
                light = tail*tail * (155 / (1 + d*d*.04) + 75 / (1 + d*d*.0015))
                dx, dy = u + (-74 if i else 74), v + (-53 if i else 53)
                dist = sqrt(dx*dx + dy*dy)
                light += 250 / (1 + dist*dist*.002) + 150 / (1 + (dist-22)**2)
                white += 210 / (1 + dist*dist*.009) + 160 / (1 + (dist-22)**2)
                if i:
                    gold = light
                else:
                    blue = light
            # Step through both source pixels for the same star positions.
            seed = (1664525 * seed + 1013904223) & 0xffffffff
            if seed >> 22 == 0:
                white += 40 + (seed & 127)
            seed = (1664525 * seed + 1013904223) & 0xffffffff
            haze = 1 / (1 + radius*radius*.000045)
            result.extend((int(min(255, 6 + 20*haze + gold + .09*blue + white)),
                           int(min(255, 10 + 32*haze + .66*gold + .73*blue + white)),
                           int(min(255, 26 + 85*haze + .04*gold + blue + white))))
        # Skip the unsampled source row.
        for _ in range(WIDTH * 2):
            seed = (1664525 * seed + 1013904223) & 0xffffffff
    return result
