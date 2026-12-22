(() => {
    const container = document.querySelector('#scene');
    try {
        const bytes = Uint8Array.from(atob(modelData), byte => byte.charCodeAt(0));
        const header = new DataView(bytes.buffer);
        const jsonLength = header.getUint32(12, true);
        const model = JSON.parse(new TextDecoder().decode(bytes.subarray(20, 20 + jsonLength)));
        const binStart = 28 + jsonLength;
        const types = {5126: Float32Array, 5125: Uint32Array, 5123: Uint16Array, 5121: Uint8Array};
        const sizes = {SCALAR: 1, VEC2: 2, VEC3: 3, VEC4: 4};

        // 此装配模型采用独立的顶点及索引数组。
        function attribute(index) {
            const accessor = model.accessors[index];
            const view = model.bufferViews[accessor.bufferView];
            const Type = types[accessor.componentType];
            const size = sizes[accessor.type];
            if (!Type || view.byteStride) throw Error('模型格式不受支持');
            const offset = binStart + (view.byteOffset || 0) + (accessor.byteOffset || 0);
            return new THREE.BufferAttribute(new Type(bytes.buffer, offset, accessor.count * size), size);
        }

        const assembly = new THREE.Group(); const parts = new Map();
        for (const mesh of model.meshes) {
            const group = new THREE.Group(); parts.set(mesh.name,group); assembly.add(group); for (const part of mesh.primitives) {
                const geometry = new THREE.BufferGeometry();
                geometry.setAttribute('position', attribute(part.attributes.POSITION));
                if (part.indices !== undefined) geometry.setIndex(attribute(part.indices));
                if (part.attributes.NORMAL !== undefined) geometry.setAttribute('normal', attribute(part.attributes.NORMAL));
                else geometry.computeVertexNormals();
                const data = model.materials[part.material];
                const [r,g,b,a] = data.pbrMetallicRoughness.baseColorFactor;
                const material = new THREE.MeshStandardMaterial({
                    color: new THREE.Color(r,g,b), opacity: a, transparent: a < 1,
                    depthWrite: a === 1, side: THREE.DoubleSide, roughness: 0.72, flatShading: true
                });
                const item = new THREE.Mesh(geometry, material); if(mesh.name==="Acrylic"){material.opacity=0.12;item.renderOrder=10;const edges=new THREE.EdgesGeometry(geometry,25);item.add(new THREE.LineSegments(edges,new THREE.LineBasicMaterial({color:0x5298ac,transparent:true,opacity:0.65})));} group.add(item);
            }
        }
        const scene = new THREE.Scene();
        scene.background = new THREE.Color(0xe9edf1);
        scene.add(assembly, new THREE.HemisphereLight(0xffffff, 0x526678, 2));
        const bounds = new THREE.Box3().setFromObject(assembly);
        assembly.position.sub(bounds.getCenter(new THREE.Vector3()));
        const camera = new THREE.PerspectiveCamera(38, 1, 0.001, 3);
        const light = new THREE.DirectionalLight(0xffffff, 2);
        light.position.set(0.3, 0.6, 0.2);
        scene.add(light);
        const renderer = new THREE.WebGLRenderer({antialias:true});
        renderer.setPixelRatio(Math.min(devicePixelRatio, 2));
        container.replaceChildren(renderer.domElement);
        let azimuth = 0.65, elevation = 0.85, distance = 0.17, pointer = null;
        function draw() {
            camera.position.setFromSphericalCoords(distance, Math.PI/2-elevation, azimuth);
            camera.lookAt(0,0,0);
            renderer.render(scene,camera);
        }
        function resize() {
            camera.aspect = container.clientWidth / container.clientHeight;
            camera.updateProjectionMatrix();
            renderer.setSize(container.clientWidth, container.clientHeight);
            draw();
        }
        container.onpointerdown = event => {
            pointer = event.pointerId;
            container.setPointerCapture(pointer);
        };
        container.onpointerup = container.onpointercancel = () => { pointer = null; };
        container.onpointermove = event => {
            if (pointer !== event.pointerId) return;
            azimuth -= event.movementX * 0.008;
            elevation = Math.max(-1.55, Math.min(1.55, elevation + event.movementY * 0.008));
            draw();
        };
        container.addEventListener('wheel', event => {
            event.preventDefault();
            distance = Math.max(0.06, Math.min(0.5, distance * Math.exp(event.deltaY * 0.001)));
            draw();
        }, {passive:false});
                const cover = parts.get('Acrylic');
        const housing = parts.get('Housing');
        const hardware = parts.get('Fasteners');
        const boards = [...parts.entries()].filter(([name])=>name.startsWith('PCB_')).map(([,part])=>part);
        const slider = document.querySelector('#slide');
        const modes = [...document.querySelectorAll('[data-mode]')];
        let mode = 'assembled';

        function updateAssembly() {
            const slide = Number(slider.value);
            const exploded = mode === 'exploded';
            cover.position.z = slide * 0.001;
            cover.position.y = exploded ? 0.027 : 0;
            cover.visible = mode !== 'inside';
            housing.position.y = exploded ? -0.023 : 0;
            hardware.position.y = exploded ? 0.016 : 0;
            for (const board of boards) board.position.y = exploded ? 0.005 : 0;
            document.querySelector('#amount').value = slide + ' mm';
            slider.disabled = mode === 'inside';
            for (const button of modes) button.setAttribute('aria-pressed',button.dataset.mode === mode);
            draw();
        }
        for (const button of modes) button.onclick = () => {
            mode = button.dataset.mode;
            slider.value = 0;
            distance = mode === 'exploded' ? 0.23 : 0.17;
            updateAssembly();
        };
        slider.oninput = () => {
            if (Number(slider.value) > 27) distance = Math.max(distance,0.24);
            updateAssembly();
        };
        document.querySelector('#reset').onclick = () => {
            azimuth = 0.65;
            elevation = 0.85;
            distance = mode === 'exploded' || Number(slider.value) > 27 ? 0.24 : 0.17;
            draw();
        };
        window.addEventListener('resize', resize);
        resize();
    } catch (error) {
        document.querySelector('#status').textContent = '· 当前显示装配图';
        console.error(error);
    }
})();

