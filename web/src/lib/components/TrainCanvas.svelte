<script lang="ts">
  import { onMount } from "svelte";
  import { day, telemetry, whistleBurst } from "../ble/trainClient";
  let canvas: HTMLCanvasElement;
  let failed = false;
  onMount(() => {
    let disposed = false,
      cleanup = () => {};
    import("three")
      .then((T) => {
        if (disposed) return;
        const renderer = new T.WebGLRenderer({
          canvas,
          alpha: true,
          antialias: true,
        });
        renderer.setPixelRatio(Math.min(window.devicePixelRatio, 2));
        const scene = new T.Scene(),
          camera = new T.OrthographicCamera(-4, 4, 3, -3, 0.1, 80);
        camera.position.set(5, 4, 11);
        camera.lookAt(0, 1.35, 0);
        const sun = new T.DirectionalLight(0xffefd8, 2.4);
        sun.position.set(4, 8, 6);
        scene.add(sun, new T.HemisphereLight(0xf1ffff, 0xa0bdd8, 1.7));
        const red = 0xb51d32,
          gold = 0xf5b648,
          black = 0x172531,
          pine = 0x096252,
          snow = 0xf4ffff;
        function mesh(
          geo: import("three").BufferGeometry,
          color: number,
          x: number,
          y: number,
          z: number,
          parent: import("three").Object3D = scene,
        ) {
          const m = new T.Mesh(
            geo,
            new T.MeshStandardMaterial({ color, flatShading: true }),
          );
          m.position.set(x, y, z);
          parent.add(m);
          return m;
        }
        function box(
          w: number,
          h: number,
          d: number,
          c: number,
          x: number,
          y: number,
          z: number,
          parent = scene as import("three").Object3D,
        ) {
          return mesh(new T.BoxGeometry(w, h, d), c, x, y, z, parent);
        }
        function cylinder(
          r: number,
          h: number,
          c: number,
          x: number,
          y: number,
          z: number,
        ) {
          return mesh(new T.CylinderGeometry(r, r, h, 24), c, x, y, z);
        }
        for (let i = -12; i <= 12; i++)
          box(0.22, 0.09, 1.98, 0x68423a, i * 0.55, -0.08, 0);
        for (const side of [-1, 1])
          box(15, 0.11, 0.13, 0x7d919b, 0, 0, side * 0.73);
        box(30, 0.15, 18, 0xc0e2f0, 0, -0.2, 0);
        for (const [x, z, h] of [
          [-5, -2, 3],
          [-4, -3, 2],
          [-2, -5, 3],
          [1, -6, 2],
          [2, -4, 2.9],
          [3, -3, 2],
          [5, -1, 3],
          [6, 1, 2],
          [-3, 2, 1.4],
        ]) {
          for (let j = 0; j < 3; j++) {
            let r = h * (0.26 - 0.05 * j),
              y = h * (0.3 + j * 0.23);
            mesh(new T.ConeGeometry(r, h * 0.52, 8), pine, x, y, z);
            mesh(
              new T.ConeGeometry(r * 0.9, h * 0.48, 8),
              snow,
              x,
              y + 0.095,
              z,
            );
          }
        }
        box(4.85, 0.32, 1.58, red, 0, 1, 0);
        box(4.9, 0.065, 1.61, gold, 0, 1.16, 0);
        box(1.7, 1.72, 1.55, red, -1.47, 2, 0);
        for (const z of [-0.79, 0.79]) {
          for (const x of [-1.86, -1.08]) {
            box(0.63, 0.82, 0.055, gold, x, 2.22, z);
            box(0.52, 0.71, 0.07, 0xffdb91, x, 2.22, z);
            box(0.05, 0.72, 0.09, red, x, 2.22, z);
          }
          box(1.65, 0.09, 0.04, pine, -1.47, 1.57, z);
        }
        box(2, 0.18, 1.92, pine, -1.47, 2.97, 0);
        box(2.03, 0.095, 1.95, snow, -1.47, 3.09, 0);
        cylinder(0.69, 2.75, pine, 0.71, 1.84, 0).rotation.z = Math.PI / 2;
        for (const x of [-0.46, 0.36, 1.27, 2.08])
          cylinder(0.73, 0.09, gold, x, 1.84, 0).rotation.z = Math.PI / 2;
        cylinder(0.62, 0.16, black, 2.17, 1.84, 0).rotation.z = Math.PI / 2;
        cylinder(0.29, 0.43, gold, 0.12, 2.57, 0);
        cylinder(0.26, 0.65, black, 1.42, 2.75, 0);
        cylinder(0.38, 0.17, red, 1.42, 3.1, 0);
        cylinder(0.39, 0.06, gold, 1.42, 3.21, 0);
        const lamp = cylinder(0.24, 0.18, gold, 2.31, 1.9, 0);
        lamp.rotation.z = Math.PI / 2;
        lamp.material.emissive.set(0xffe6a1);
        const beam = new T.SpotLight(0xffda73, 0, 6, 0.45, 0.6);
        beam.position.set(2.48, 1.9, 0);
        beam.target.position.set(5, 0, 0);
        scene.add(beam, beam.target);
        for (let j = -3; j <= 3; j++)
          box(0.12, 0.78, 0.13, red, 2.55, 0.61, 0.23 * j).rotation.z = 0.5;
        const wheels: { pivot: import("three").Group; r: number }[] = [];
        for (const z of [-0.76, 0.76])
          for (const x of [-1.65, -0.45, 0.75, 1.78]) {
            let r = x > 1 ? 0.37 : 0.52,
              y = r + 0.06;
            const pivot = new T.Group();
            scene.add(pivot);
            pivot.position.set(x, y, z);
            cylinder(r, 0.17, black, x, y, z).rotation.x = Math.PI / 2;
            cylinder(r * 0.84, 0.19, red, x, y, z).rotation.x = Math.PI / 2;
            for (let j = 0; j < 6; j++)
              box(0.052, r * 1.58, 0.22, gold, 0, 0, 0, pivot).rotation.z =
                (j * Math.PI) / 6;
            cylinder(0.14, 0.25, gold, x, y, z).rotation.x = Math.PI / 2;
            wheels.push({ pivot, r });
          }
        const steam = Array.from({ length: 24 }, () => {
          const puff = mesh(new T.IcosahedronGeometry(0.13, 1), snow, 0, 0, 0);
          puff.visible = false;
          puff.material.transparent = true;
          puff.material.depthWrite = false;
          return { puff, age: 2, drift: 0 };
        });
        // Gentle falling snow particles around the locomotive
        const flakeCount = 200;
        const flakePos = new Float32Array(flakeCount * 3);
        const flakeSpeed = new Float32Array(flakeCount);
        for (let i = 0; i < flakeCount; i++) {
          flakePos[i * 3] = (Math.random() - 0.5) * 16;
          flakePos[i * 3 + 1] = Math.random() * 7;
          flakePos[i * 3 + 2] = (Math.random() - 0.5) * 10;
          flakeSpeed[i] = 0.55 + Math.random() * 0.7;
        }
        const snowGeo = new T.BufferGeometry();
        snowGeo.setAttribute("position", new T.BufferAttribute(flakePos, 3));
        const snowMat = new T.PointsMaterial({
          color: 0xffffff,
          size: 0.11,
          transparent: true,
          opacity: 0.85,
          depthWrite: false,
        });
        const snowPoints = new T.Points(snowGeo, snowMat);
        scene.add(snowPoints);
        const observer = new ResizeObserver(() => {
          let w = canvas.clientWidth,
            h = canvas.clientHeight,
            span = Math.max(2.45, (3.65 * h) / w);
          camera.top = span;
          camera.bottom = -span;
          camera.right = (span * w) / h;
          camera.left = -camera.right;
          camera.updateProjectionMatrix();
          renderer.setSize(w, h, false);
        });
        observer.observe(canvas);
        let last = performance.now(),
          previous = 0,
          budget = 0,
          lastWhistle = $whistleBurst;
        renderer.setAnimationLoop((now) => {
          const dt = Math.max(0, Math.min(0.06, (now - last) / 1000));
          last = now;
          const speed = $telemetry.speed / 100;
          for (const { pivot, r } of wheels)
            pivot.rotation.z -= (dt * speed * 4) / r;
          beam.intensity = $telemetry.lamp / 7;
          lamp.material.emissiveIntensity = $telemetry.lamp / 100;
          if ($whistleBurst !== lastWhistle) {
            lastWhistle = $whistleBurst;
            budget += 6;
          }
          budget += dt * Math.abs(speed) * 10 + Math.abs(speed - previous) * 5;
          previous = speed;
          const posAttr = snowGeo.getAttribute(
            "position",
          ) as import("three").BufferAttribute;
          for (let i = 0; i < flakeCount; i++) {
            let x = flakePos[i * 3] - dt * (0.3 + speed * 0.9);
            let y = flakePos[i * 3 + 1] - dt * flakeSpeed[i];
            if (y < -0.2) {
              y = 6.8;
              x = (Math.random() - 0.5) * 16;
            }
            if (x < -8) x += 16;
            if (x > 8) x -= 16;
            flakePos[i * 3] = x;
            flakePos[i * 3 + 1] = y;
          }
          posAttr.needsUpdate = true;
          for (const p of steam) {
            if (p.age >= 1.4 && budget >= 1) {
              p.age = 0;
              budget--;
              p.drift = -speed * 1.6;
            }
            p.age += dt;
            p.puff.visible = p.age < 1.4;
            if (p.puff.visible) {
              p.puff.position.set(
                1.42 + p.drift * p.age,
                3.24 + p.age,
                0.08 * Math.sin(p.age * 4),
              );
              p.puff.scale.setScalar(1 + 2 * p.age);
              p.puff.material.opacity = 0.8 - p.age * 0.55;
            }
          }
          sun.intensity = $day ? 3.5 : 2.4;
          snowPoints.visible = !window.matchMedia(
            "(prefers-reduced-motion: reduce)",
          ).matches;
          renderer.render(scene, camera);
        });
        cleanup = () => {
          observer.disconnect();
          renderer.setAnimationLoop(null);
          scene.traverse((o) => {
            if (o instanceof T.Mesh || o instanceof T.Points) {
              o.geometry.dispose();
              (o.material as import("three").Material).dispose();
            }
          });
          renderer.dispose();
        };
      })
      .catch(() => (failed = true));
    return () => {
      disposed = true;
      cleanup();
    };
  });
</script>

<canvas bind:this={canvas} aria-label="Live locomotive"></canvas>
{#if failed}<p class="fallback">
    3D view unavailable · Controls still work
  </p>{/if}

<style>
  canvas {
    display: block;
    width: 100%;
    height: 100%;
  }
  .fallback {
    position: absolute;
    inset: 40% 0;
    text-align: center;
  }
</style>
