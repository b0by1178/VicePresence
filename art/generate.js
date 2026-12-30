// Optional header rebuild using Inkscape and ImageMagick. Run from project root.
const fs=require('fs'),run=require('child_process').execFileSync;
run('inkscape',['art/header.svg','--export-width=956','--export-filename=art/header.png']);
const raw=run('magick',['art/header.png','-depth','8','BGRA:-'],{maxBuffer:3000000});
if(raw.length!==956*208*4)throw Error('size');
let h='#pragma once\nstatic constexpr uint32_t viceHeader[] = {\n';
for(let i=0;i<raw.length;i+=4){
 const a=raw[i+3];for(let j=i;j<i+3;j++)raw[j]=Math.round(raw[j]*a/255);
 h+='0x'+raw.readUInt32LE(i).toString(16)+',';if(i%64===60)h+='\n';
}
fs.writeFileSync('src/header.hpp',h+'};\n');
