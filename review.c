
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
        "<title>CKP CMP Analyzer - Revision V1.4</title>\n"

        "<style>\n"
        "body{font-family:Arial;background:#151922;color:#eee;"
        "margin:20px}\n"
        "h1{color:#55baff}\n"
        ".panel{background:#222936;padding:15px;"
        "border-radius:9px;margin-bottom:15px}\n"
        "canvas{width:100%%;background:#111;border:1px solid #555}\n"
        "table{width:100%%;border-collapse:collapse;font-size:13px}\n"
        "th,td{padding:8px;border-bottom:1px solid #444;text-align:left}\n"
        "th{background:#303b4b;position:sticky;top:0}\n"
        "tr:hover{background:#354258;cursor:pointer}\n"
        "tr.selected{background:#465775}\n"
        "input,select,button{padding:9px;margin:4px;"
        "border-radius:5px;border:0}\n"
        "button{background:#1685d5;color:white;cursor:pointer}\n"
        ".false{color:#ff7777}\n"
        ".correct{color:#64df91}\n"
        ".doubt{color:#ffca65}\n"
        ".tablebox{max-height:450px;overflow:auto}\n"
        "</style>\n"
        "</head>\n<body>\n"

        "<h1>CKP / CMP SIGNAL ANALYZER V1.4</h1>\n"
        "<p>Revision manual de flancos detectados</p>\n"

        "<div class=\"panel\">\n"
        "<h3>Imagen original y detecciones</h3>\n"
        "<canvas id=\"wave\"></canvas>\n"
        "</div>\n"

        "<div class=\"panel\">\n"
        "<h3>Editar flanco seleccionado</h3>\n"
        "<div id=\"selected\">Selecciona un flanco de la tabla.</div>\n"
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
        "<button onclick=\"downloadCSV()\">Descargar CSV revisado</button>\n"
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
        "const img=new Image();\n"
        "img.src='%s';\n"

        "const canvas=document.getElementById('wave');\n"
        "const ctx=canvas.getContext('2d');\n"

        "function draw(){\n"
        " if(!img.complete||!img.naturalWidth)return;\n"
        " canvas.width=img.naturalWidth;\n"
        " canvas.height=img.naturalHeight;\n"
        " ctx.drawImage(img,0,0);\n"
        " edges.forEach((e,i)=>{\n"
        "  ctx.beginPath();\n"
        "  ctx.strokeStyle=e.signal==='CKP'?'#ff3030':'#258cff';\n"
        "  ctx.lineWidth=i===selected?3:1;\n"
        "  let y1=e.signal==='CKP'?300:150;\n"
        "  let y2=e.signal==='CKP'?425:280;\n"
        "  ctx.moveTo(e.x,y1);ctx.lineTo(e.x,y2);ctx.stroke();\n"
        "  if(i===selected){\n"
        "   ctx.fillStyle='#ffff00';ctx.fillRect(e.x-3,y1,6,y2-y1);\n"
        "  }\n"
        " });\n"
        "}\n"

        "img.onload=draw;\n"

        "function selectEdge(i){\n"
        " selected=i;let e=edges[i];\n"
        " document.getElementById('selected').textContent="
        "'Seleccionado: '+e.signal+' - Flanco '+e.index;\n"
        " document.getElementById('editX').value=e.x;\n"
        " document.getElementById('editState').value=e.state;\n"
        " document.getElementById('editReview').value=e.review;\n"
        " renderTable();draw();\n"
        "}\n"

        "function applyEdit(){\n"
        " if(selected<0)return;\n"
        " let x=Number(document.getElementById('editX').value);\n"
        " if(!Number.isInteger(x)||x<0||x>=canvas.width){"
        "alert('Posicion X invalida');return;}\n"
        " edges[selected].x=x;\n"
        " edges[selected].state=Number(document.getElementById('editState').value);\n"
        " edges[selected].review=document.getElementById('editReview').value;\n"
        " renderTable();draw();\n"
        "}\n"

        "function renderTable(){\n"
        " let filter=document.getElementById('filter').value;\n"
        " let html='';\n"
        " let shown=0;\n"
        " edges.forEach((e,i)=>{\n"
        "  if(filter!=='TODOS'&&e.signal!==filter)return;\n"
        "  shown++;\n"
        "  let cls=e.review==='CORRECTA'?'correct':"
        "e.review==='FALSA'?'false':"
        "e.review==='DUDOSA'?'doubt':'';\n"
        "  html+=`<tr class=\"${i===selected?'selected':''}\" "
        "onclick=\"selectEdge(${i})\">"
        "<td>${e.signal}</td><td>${e.index}</td>"
        "<td>${e.x}</td><td>${e.state}</td>"
        "<td class=\"${cls}\">${e.review}</td></tr>`;\n"
        " });\n"
        " document.getElementById('rows').innerHTML=html;\n"
        " document.getElementById('counts').textContent="
        "'Mostrando '+shown+' de '+edges.length+' flancos';\n"
        "}\n"

        "function downloadCSV(){\n"
        " let csv='SENAL;FLANCO;X_PIXEL;ESTADO;REVISION\\n';\n"
        " edges.forEach(e=>{\n"
        "  csv+=`${e.signal};${e.index};${e.x};${e.state};${e.review}\\n`;\n"
        " });\n"
        " let blob=new Blob(['\\ufeff'+csv],"
        "{type:'text/csv;charset=utf-8;'});\n"
        " let url=URL.createObjectURL(blob);\n"
        " let a=document.createElement('a');\n"
        " a.href=url;a.download='flancos_revisados.csv';a.click();\n"
        " URL.revokeObjectURL(url);\n"
        "}\n"

        "renderTable();\n"
        "</script>\n"
        "</body></html>\n",
        image_filename
    );

    if (fclose(file) != 0) {
        perror("Error cerrando HTML");
        return 0;
    }

    return 1;
}
