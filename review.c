#include "review.h"
#include <stdio.h>

static void write_edges(
    FILE *file,
    const char *name,
    const detected_signal_t *signal)
{
    size_t i;

    for (i = 0; i < signal->count; i++) {
        fprintf(file,
            "{\"signal\":\"%s\",\"index\":%zu,"
            "\"x\":%d,\"state\":%u,"
            "\"review\":\"PENDIENTE\"},\n",
            name,
            i,
            signal->edges[i].x,
            signal->edges[i].state
        );
    }
}

int generate_review_html(
    const detected_signal_t *ckp,
    const detected_signal_t *cmp,
    const char *html_filename,
    const char *image_filename)
{
    FILE *file;

    if (!ckp || !cmp || !html_filename || !image_filename)
        return 0;

    file = fopen(html_filename, "w");

    if (!file) {
        perror("Error creando revision.html");
        return 0;
    }

    fprintf(file,
        "<!DOCTYPE html>\n"
        "<html lang=\"es\">\n"
        "<head>\n"
        "<meta charset=\"UTF-8\">\n"
        "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">\n"
        "<title>CKP CMP Analyzer - Revision V1.5</title>\n"
        "<style>\n"
        "*{box-sizing:border-box}\n"
        "body{font-family:Arial;background:#151922;color:#eee;margin:20px}\n"
        "h1{color:#55baff}\n"
        ".panel{background:#222936;padding:15px;border-radius:9px;margin-bottom:15px;overflow-x:auto}\n"
        "canvas{max-width:100%%;height:auto;display:block;background:#111;border:1px solid #555;cursor:crosshair}\n"
        "table{width:100%%;border-collapse:collapse;font-size:13px}\n"
        "th,td{padding:8px;border-bottom:1px solid #444;text-align:left}\n"
        "th{background:#303b4b;position:sticky;top:0}\n"
        "tr:hover{background:#354258;cursor:pointer}\n"
        "tr.selected{background:#465775}\n"
        "input,select,button{padding:9px;margin:4px;border-radius:5px;border:0}\n"
        "button{background:#1685d5;color:white;cursor:pointer}\n"
        "button:hover{filter:brightness(1.1)}\n"
        ".btn-add{background:#28a745}\n"
        ".btn-del{background:#d9534f}\n"
        ".btn-accept-all{background:#20c997;color:#111;font-weight:bold}\n"
        ".false{color:#ff7777}\n"
        ".correct{color:#64df91}\n"
        ".doubt{color:#ffca65}\n"
        ".tablebox{max-height:450px;overflow:auto}\n"
        ".hud{display:flex;justify-content:space-between;align-items:center;flex-wrap:wrap;gap:8px;margin-bottom:8px;font-size:13px;color:#bbb}\n"
        ".coords{font-family:monospace;background:#111;color:#64df91;padding:5px 10px;border-radius:4px;font-size:14px}\n"
        "</style>\n"
        "</head>\n<body>\n"

        "<h1>CKP / CMP SIGNAL ANALYZER V1.5</h1>\n"
        "<p>Revision manual e interactiva de flancos detectados</p>\n"

        "<div class=\"panel\">\n"
        "<div class=\"hud\">\n"
        "<span><b>Clic:</b> seleccionar | <b>Arrastrar linea:</b> mover X | <b>Doble clic en banda CKP/CMP:</b> agregar flanco</span>\n"
        "<span class=\"coords\" id=\"mouseCoords\">X: --- | Y: ---</span>\n"
        "</div>\n"
        "<canvas id=\"wave\"></canvas>\n"
        "</div>\n"

        "<div class=\"panel\">\n"
        "<h3>Editar flanco seleccionado</h3>\n"
        "<div id=\"selected\">Selecciona un flanco de la tabla o haz clic sobre una linea en la imagen.</div>\n"
        "Posicion X: <input id=\"editX\" type=\"number\">\n"
        "Estado: <select id=\"editState\">"
        "<option value=\"0\">0</option>"
        "<option value=\"1\">1</option></select>\n"
        "Revision: <select id=\"editReview\">"
        "<option>PENDIENTE</option>"
        "<option>CORRECTA</option>"
        "<option>DUDOSA</option>"
        "<option>FALSA</option>"
        "</select>\n"
        "<button onclick=\"applyEdit()\">Aplicar cambios</button>\n"
        "<button class=\"btn-del\" onclick=\"deleteSelected()\">Eliminar flanco</button>\n"
        "<hr style=\"border-color:#333;margin:12px 0\">\n"
        "<b>Agregar flanco manual:</b> "
        "Señal: <select id=\"newSignal\"><option value=\"CKP\">CKP</option><option value=\"CMP\">CMP</option></select>\n"
        "X: <input id=\"newX\" type=\"number\" placeholder=\"ej. 300\" style=\"width:90px\">\n"
        "Estado: <select id=\"newState\"><option value=\"1\">1</option><option value=\"0\">0</option></select>\n"
        "<button class=\"btn-add\" onclick=\"addManualEdge()\">+ Agregar flanco</button>\n"
        "<div style=\"float:right\">\n"
        "<button class=\"btn-accept-all\" onclick=\"acceptAllPending()\">Aceptar todas las señales</button>\n"
        "<button onclick=\"downloadCSV()\">Descargar CSV revisado</button>\n"
        "</div>\n"
        "<div style=\"clear:both\"></div>\n"
        "</div>\n"

        "<div class=\"panel\">\n"
        "<h3>Tabla de flancos</h3>\n"
        "Filtrar: <select id=\"filter\" onchange=\"renderTable()\">"
        "<option>TODOS</option>"
        "<option>CKP</option>"
        "<option>CMP</option>"
        "</select>\n"
        "<span id=\"counts\"></span>\n"
        "<div class=\"tablebox\">\n"
        "<table>\n"
        "<thead><tr>"
        "<th>Señal</th><th>Flanco</th><th>X</th>"
        "<th>Estado</th><th>Revision</th>"
        "</tr></thead>\n"
        "<tbody id=\"rows\"></tbody>\n"
        "</table></div></div>\n"

        "<script>\n"
        "const edges=[\n"
    );

    write_edges(file, "CKP", ckp);
    write_edges(file, "CMP", cmp);

    fprintf(file,
        "];\n"
        "let selected=-1;\n"
        "let isDragging=false;\n"
        "const img=new Image();\n"
        "img.src='%s';\n"

        "const canvas=document.getElementById('wave');\n"
        "const ctx=canvas.getContext('2d');\n"

        "function getBandY(sig){\n"
        " const isFnirsi=(img.naturalWidth<=700&&img.naturalHeight<=500);\n"
        " if(isFnirsi){\n"
        "  return sig==='CKP'?{y1:205,y2:300}:{y1:120,y2:205};\n"
        " }\n"
        " return sig==='CKP'?{y1:300,y2:425}:{y1:150,y2:280};\n"
        "}\n"

        "function reindexEdges(keepRef){\n"
        " edges.sort((a,b)=>{\n"
        "  if(a.signal!==b.signal)return a.signal==='CKP'?-1:1;\n"
        "  return a.x-b.x;\n"
        " });\n"
        " let ckpIdx=0,cmpIdx=0;\n"
        " edges.forEach(e=>{\n"
        "  e.index=(e.signal==='CKP')?ckpIdx++:cmpIdx++;\n"
        " });\n"
        " if(keepRef)selected=edges.indexOf(keepRef);\n"
        "}\n"

        "function draw(){\n"
        " if(!img.complete||!img.naturalWidth)return;\n"
        " canvas.width=img.naturalWidth;\n"
        " canvas.height=img.naturalHeight;\n"
        " ctx.drawImage(img,0,0);\n"
        " edges.forEach((e,i)=>{\n"
        "  ctx.beginPath();\n"
        "  ctx.strokeStyle=e.signal==='CKP'?'#ff3030':'#258cff';\n"
        "  ctx.lineWidth=i===selected?3:1.5;\n"
        "  const b=getBandY(e.signal);\n"
        "  ctx.moveTo(e.x,b.y1);ctx.lineTo(e.x,b.y2);ctx.stroke();\n"
        "  if(i===selected){\n"
        "   ctx.fillStyle='rgba(255,255,0,0.45)';ctx.fillRect(e.x-3,b.y1,6,b.y2-b.y1);\n"
        "  }\n"
        " });\n"
        "}\n"

        "img.onload=draw;\n"
        "function getCanvasCoords(evt){\n"
        " const rect=canvas.getBoundingClientRect();\n"
        " const scaleX=canvas.width/rect.width;\n"
        " const scaleY=canvas.height/rect.height;\n"
        " return {\n"
        "  x:Math.round((evt.clientX-rect.left)*scaleX),\n"
        "  y:Math.round((evt.clientY-rect.top)*scaleY)\n"
        " };\n"
        "}\n"

        "function findEdgeAt(pos){\n"
        " let best=-1,bestDist=8;\n"
        " edges.forEach((e,i)=>{\n"
        "  const b=getBandY(e.signal);\n"
        "  if(pos.y>=b.y1-5&&pos.y<=b.y2+5){\n"
        "   let d=Math.abs(pos.x-e.x);\n"
        "   if(d<=bestDist){bestDist=d;best=i;}\n"
        "  }\n"
        " });\n"
        " return best;\n"
        "}\n"

        "canvas.addEventListener('mousedown',evt=>{\n"
        " if(!canvas.width)return;\n"
        " const pos=getCanvasCoords(evt);\n"
        " const hit=findEdgeAt(pos);\n"
        " if(hit>=0){\n"
        "  selectEdge(hit);\n"
        "  isDragging=true;\n"
        " }\n"
        "});\n"

        "canvas.addEventListener('mousemove',evt=>{\n"
        " if(!canvas.width)return;\n"
        " const pos=getCanvasCoords(evt);\n"
        " document.getElementById('mouseCoords').textContent='X: '+pos.x+' | Y: '+pos.y;\n"
        " if(isDragging&&selected>=0){\n"
        "  const clampedX=Math.max(0,Math.min(canvas.width-1,pos.x));\n"
        "  edges[selected].x=clampedX;\n"
        "  document.getElementById('editX').value=clampedX;\n"
        "  draw();\n"
        " }else{\n"
        "  canvas.style.cursor=findEdgeAt(pos)>=0?'ew-resize':'crosshair';\n"
        " }\n"
        "});\n"

        "window.addEventListener('mouseup',()=>{\n"
        " if(isDragging&&selected>=0){\n"
        "  isDragging=false;\n"
        "  const ref=edges[selected];\n"
        "  reindexEdges(ref);\n"
        "  selectEdge(selected);\n"
        " }\n"
        "});\n"

        "canvas.addEventListener('dblclick',evt=>{\n"
        " if(!canvas.width)return;\n"
        " const pos=getCanvasCoords(evt);\n"
        " const bCKP=getBandY('CKP');\n"
        " const bCMP=getBandY('CMP');\n"
        " let sig=null;\n"
        " if(pos.y>=bCKP.y1-5&&pos.y<=bCKP.y2+5)sig='CKP';\n"
        " else if(pos.y>=bCMP.y1-5&&pos.y<=bCMP.y2+5)sig='CMP';\n"
        " if(!sig)return;\n"
        " const sameSig=edges.filter(e=>e.signal===sig&&e.x<pos.x);\n"
        " const prev=sameSig.length?sameSig[sameSig.length-1]:null;\n"
        " const nextState=prev?(prev.state===1?0:1):1;\n"
        " const newObj={signal:sig,index:0,x:pos.x,state:nextState,review:'CORRECTA'};\n"
        " edges.push(newObj);\n"
        " reindexEdges(newObj);\n"
        " selectEdge(selected);\n"
        "});\n"

        "function selectEdge(i){\n"
        " selected=i;\n"
        " if(i<0){\n"
        "  document.getElementById('selected').textContent='Selecciona un flanco de la tabla.';\n"
        "  renderTable();draw();return;\n"
        " }\n"
        " let e=edges[i];\n"
        " document.getElementById('selected').textContent='Seleccionado: '+e.signal+' - Flanco '+e.index;\n"
        " document.getElementById('editX').value=e.x;\n"
        " document.getElementById('editState').value=e.state;\n"
        " document.getElementById('editReview').value=e.review;\n"
        " renderTable();draw();\n"
        "}\n"

        "function applyEdit(){\n"
        " if(selected<0)return;\n"
        " let x=Number(document.getElementById('editX').value);\n"
        " if(!Number.isInteger(x)||x<0||x>=canvas.width){alert('Posicion X invalida');return;}\n"
        " const ref=edges[selected];\n"
        " ref.x=x;\n"
        " ref.state=Number(document.getElementById('editState').value);\n"
        " ref.review=document.getElementById('editReview').value;\n"
        " reindexEdges(ref);\n"
        " selectEdge(selected);\n"
        "}\n"

        "function addManualEdge(){\n"
        " const sig=document.getElementById('newSignal').value;\n"
        " const x=Number(document.getElementById('newX').value);\n"
        " const st=Number(document.getElementById('newState').value);\n"
        " if(!Number.isInteger(x)||x<0||(canvas.width&&x>=canvas.width)){alert('Posicion X invalida');return;}\n"
        " const newObj={signal:sig,index:0,x:x,state:st,review:'CORRECTA'};\n"
        " edges.push(newObj);\n"
        " reindexEdges(newObj);\n"
        " selectEdge(selected);\n"
        "}\n"

        "function deleteSelected(){\n"
        " if(selected<0)return;\n"
        " edges.splice(selected,1);\n"
        " reindexEdges(null);\n"
        " selectEdge(-1);\n"
        "}\n"

        "function acceptAllPending(){\n"
        " edges.forEach(e=>{\n"
        "  if(e.review==='PENDIENTE')e.review='CORRECTA';\n"
        " });\n"
        " if(selected>=0)document.getElementById('editReview').value=edges[selected].review;\n"
        " renderTable();\n"
        "}\n"

        "function renderTable(){\n"
        " let filter=document.getElementById('filter').value;\n"
        " let tbody=document.getElementById('rows');\n"
        " tbody.innerHTML='';\n"
        " let shown=0;\n"
        " edges.forEach((e,i)=>{\n"
        "  if(filter!=='TODOS'&&e.signal!==filter)return;\n"
        "  shown++;\n"
        "  let tr=document.createElement('tr');\n"
        "  if(i===selected)tr.className='selected';\n"
        "  tr.onclick=()=>selectEdge(i);\n"
        "  let cls=e.review==='CORRECTA'?'correct':e.review==='FALSA'?'false':e.review==='DUDOSA'?'doubt':'';\n"
        "  [e.signal,e.index,e.x,e.state,e.review].forEach((val,col)=>{\n"
        "   let td=document.createElement('td');\n"
        "   if(col===4&&cls)td.className=cls;\n"
        "   td.textContent=val;\n"
        "   tr.appendChild(td);\n"
        "  });\n"
        "  tbody.appendChild(tr);\n"
        " });\n"
        " document.getElementById('counts').textContent='Mostrando '+shown+' de '+edges.length+' flancos';\n"
        "}\n"

        "function downloadCSV(){\n"
        " reindexEdges(selected>=0?edges[selected]:null);\n"
        " let csv='SENAL;FLANCO;X_PIXEL;ESTADO;REVISION\\n';\n"
        " edges.forEach(e=>{\n"
        "  csv+=e.signal+';'+e.index+';'+e.x+';'+e.state+';'+e.review+'\\n';\n"
        " });\n"
        " let blob=new Blob(['\\ufeff'+csv],{type:'text/csv;charset=utf-8;'});\n"
        " let url=URL.createObjectURL(blob);\n"
        " let a=document.createElement('a');\n"
        " a.href=url;a.download='flancos_revisados.csv';a.click();\n"
        " URL.revokeObjectURL(url);\n"
        "}\n"

        "renderTable();\n"
        "<" "/script>\n"
        "<" "/body><" "/html>\n",
        image_filename
    );

    if (fclose(file) != 0) {
        perror("Error cerrando HTML");
        return 0;
    }

    return 1;
}
