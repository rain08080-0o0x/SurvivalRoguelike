// Build the game-side spatial index and independently readable mesh payloads.
export function packStreamMesh(gltf, binary) {
  const buckets = new Map();
  const input = new DataView(binary.buffer, binary.byteOffset, binary.byteLength);
  const vertexBytes = 28;
  const headerBytes = 16;
  const recordBytes = 32;
  for (const mesh of gltf.meshes) for (const primitive of mesh.primitives) {
    const {POSITION, NORMAL} = primitive.attributes;
    const position = gltf.accessors[POSITION], normal = gltf.accessors[NORMAL];
    const offset = accessor => (gltf.bufferViews[accessor.bufferView].byteOffset ?? 0) + (accessor.byteOffset ?? 0);
    if (primitive.indices !== undefined || primitive.mode !== 4 ||
        position.componentType !== 5126 || normal.componentType !== 5126 ||
        position.count !== normal.count || position.count % 3 !== 0)
      throw Error('Unexpected Web terrain geometry layout');
    const positionOffset = offset(position), normalOffset = offset(normal);
    const color = gltf.materials[primitive.material].pbrMetallicRoughness.baseColorFactor;
    const sourcePoint = index => {
      const base = positionOffset + index * 12;
      return [input.getFloat32(base, true), input.getFloat32(base + 4, true), -input.getFloat32(base + 8, true)];
    };
    for (let i = 0; i < position.count; i += 3) {
      // Return from glTF coordinates to the original game-space winding.
      const indices = [i, i + 2, i + 1];
      const points = indices.map(sourcePoint);
      const key = points[0].map((x, axis) => Math.floor((x + points[1][axis] + points[2][axis]) / 96)).join(',');
      let chunk = buckets.get(key);
      if (!chunk) {
        chunk = {min: [...points[0]], max: [...points[0]], vertices: []};
        buckets.set(key, chunk);
      }
      for (let vertex = 0; vertex < 3; vertex++) {
        const p = points[vertex], n = normalOffset + indices[vertex] * 12;
        for (let axis = 0; axis < 3; axis++) {
          chunk.min[axis] = Math.min(chunk.min[axis], p[axis]);
          chunk.max[axis] = Math.max(chunk.max[axis], p[axis]);
        }
        chunk.vertices.push(...p, input.getFloat32(n, true), input.getFloat32(n + 4, true),
          -input.getFloat32(n + 8, true), ...color);
      }
    }
  }
  const chunks = [...buckets.values()];
  const totalVertices = chunks.reduce((sum, chunk) => sum + chunk.vertices.length / 10, 0);
  const bytes = new Uint8Array(headerBytes + recordBytes * chunks.length + vertexBytes * totalVertices);
  const data = new DataView(bytes.buffer);
  bytes.set([78, 87, 84, 49]); // NWT1
  data.setUint32(4, chunks.length, true);
  data.setUint32(8, binary.byteLength, true);
  let payload = headerBytes + recordBytes * chunks.length;
  for (let i = 0; i < chunks.length; i++) {
    const chunk = chunks[i], record = headerBytes + i * recordBytes;
    [...chunk.min, ...chunk.max].forEach((value, axis) => data.setFloat32(record + axis * 4, value, true));
    data.setUint32(record + 24, payload, true);
    data.setUint32(record + 28, chunk.vertices.length / 10, true);
    for (let j = 0; j < chunk.vertices.length; j += 10) {
      for (let axis = 0; axis < 6; axis++)
        data.setFloat32(payload + axis * 4, chunk.vertices[j + axis], true);
      for (let channel = 0; channel < 4; channel++)
        bytes[payload + 24 + channel] = Math.round(chunk.vertices[j + 6 + channel] * 255);
      payload += vertexBytes;
    }
  }
  return bytes;
}
