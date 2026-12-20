'use strict';
const view = document.querySelector('#view');
const message = document.querySelector('#message');
const token = location.hash.slice(1);
const url = (location.protocol === 'https:' ? 'wss://' : 'ws://') + location.host;
let socket, data, busy = false, finish;
let filters = {};
let timer, nextQuery;
function requestView(action, fields, render){
    const run=()=>send(action,fields,render);
    if(busy)nextQuery=run;
    else run();
}
function onFilterChange(display){
    view.querySelectorAll('select,input').forEach(el=>el.oninput=()=>{
        clearTimeout(timer);
        if(el.type==='search')timer=setTimeout(display,180);
        else display();
    });
}
const byId = id => document.getElementById(id);
const esc = value => String(value).replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;').replaceAll('"','&quot;');
const date = value => value.split('-').reverse().join('.');
const button = (text,action,style='') => `<button type="button" aria-label="${esc(text)}" class="${style}" data-action="${action}">${text}</button>`;
const options = (values,selected) => values.map((v,i)=>`<option value="${i}" ${i===selected?'selected':''}>${esc(v)}</option>`).join('');
const back = (target='home') => button('‹ Назад',target,'back');
function notice(text='',error=false){
    message.className = error ? 'error' : '';
    message.textContent = text;
}
function ask(question,label,accept,option=''){
    const box=document.createElement('dialog');
    box.setAttribute('aria-labelledby','question');
    box.innerHTML='<h2 id="question">'+esc(question)+'</h2>'+
        (option?'<label class="check"><input type="checkbox">'+esc(option)+'</label>':'')+
        '<div class="actions"><button autofocus>Отмена</button><button class="primary">'+esc(label)+'</button></div>';
    document.body.append(box);
    const [cancel,ok]=box.querySelectorAll('button');
    cancel.onclick=()=>box.remove();
    box.oncancel=()=>box.remove();
    ok.onclick=()=>{
        box.remove();
        accept(Boolean(box.querySelector('input:checked')));
    };
    if(box.showModal)box.showModal();
    else box.setAttribute('open','');
}
function show(html){
    document.querySelector('dialog')?.remove();
    clearTimeout(timer);
    nextQuery=null;
    notice();
    view.innerHTML = html;
    window.scrollTo(0,0);
}
function connect(){
    if(!token){show('<section>Для входа отсканируйте QR-код.</section>');return;}
    socket = new WebSocket(url+'/'+token);
    socket.onopen = ()=>notice();
    socket.onclose = ()=>{
        busy=false;
        data=null;
        show(`<section><h2>Сеанс завершён</h2><p>Проверьте соединение и откройте новый сеанс. Временные записи не сохраняются.</p>${button('Начать заново','reload','primary')}</section>`);
    };
    socket.onmessage = event=>{
        const result = JSON.parse(event.data);
        busy=false;
        view.querySelectorAll('button,input,select').forEach(b=>b.disabled=false);
        if(nextQuery){
            const run=nextQuery;
            nextQuery=null;
            run();
            return;
        }
        notice();
        if(result.error){notice(result.error,true);return;}
        if(result.visible || result.events || result.received)Object.assign(data,result);
        else data=result;
        finish();
    };
}
function send(action,fields,done=home){
    if(busy)return;
    if(socket?.readyState!==WebSocket.OPEN){notice('Ожидаем подключения к серверу…');return;}
    busy=true;
    clearTimeout(timer);
    if(action!=='list' && action!=='history')
        view.querySelectorAll('input,select').forEach(el=>el.disabled=true);
    finish=done;
    view.querySelectorAll('button').forEach(b=>b.disabled=true);
    notice(action==='register'?'Создаём учётную запись…':'Выполняем запрос…');
    socket.send(JSON.stringify({action,...fields}));
}
function auth(mode='register'){
    const change=mode==='password', login=mode==='login';
    const title=change?'Смена пароля':login?'Вход в систему':'Создайте учётную запись';
    show(`<section class="auth">${change?back():''}<h1>${title}</h1>
    <p class="muted">Учебный сеанс. Используйте временный пароль. При обновлении страницы данные удалятся.</p>
    <form id="auth" autocomplete="off">
    ${change?'<label>Текущий пароль<input name="old" type="password" required></label>':'<label>Имя пользователя<input name="user" maxlength="40" autocapitalize="off" required></label>'}
    <label>${change?'Новый пароль':'Пароль'}<input name="password" type="password" minlength="8" maxlength="128" autocomplete="new-password" placeholder="Не менее 8 символов" required></label>
    ${login?'':'<label>Повторите пароль<input name="repeat" type="password" autocomplete="new-password" required></label>'}
    <label class="check"><input type="checkbox" id="reveal">Показать пароль</label>
    <button class="primary">${change?'Сохранить':login?'Войти':'Создать и войти'}</button></form>
    ${change?'':button(login?'Создать учётную запись':'Уже есть учётная запись',login?'register':'login','back')}</section>`);
    const passwords=view.querySelectorAll('input[type=password]');
    byId('reveal').onchange=e=>passwords.forEach(p=>p.type=e.target.checked?'text':'password');
    byId('auth').onsubmit=e=>{
        e.preventDefault();
        const fields=Object.fromEntries(new FormData(e.target));
        if(!login && fields.password!==fields.repeat){notice('Пароли не совпадают.',true);return;}
        delete fields.repeat;
        send(mode,fields);
    };
}
function home(){
    filters={};
    const cards=['Всего объектов','Активные','В карантине','Устранённые','В корзине'];
    show(`<div class="row"><h1>Обзор</h1>${button('Выйти','logout','back')}</div>
    <p class="muted">Пользователь · ${esc(data.user)}</p>
    <div class="stats">${[data.total,...data.counts].map((n,i)=>`<section><small>${cards[i]}</small><b class="c${i-1}">${n}</b></section>`).join('')}</div>
    <div class="stack">${button('Проверить файл','add','primary')}
    <nav class="grid">${button('Журнал угроз','list')}${button('Карантин','quarantine')}${button('Статистика','stats')}${button('Резервные копии','copies')}${button('Журнал действий','history')}${button('Смена пароля','password')}</nav></div>
    <p class="muted">Данные доступны только в этой вкладке до завершения соединения.</p>`);
}
function scan(){
    show(back()+'<section class="stack"><h1>Проверка файла</h1>'+
        '<p>Выберите учебный образец или отправьте копию файла до 5 МБ (до 25 МБ за сеанс). Не отправляйте личные данные. Оригинал останется на телефоне.</p>'+
        '<div class="grid">'+data.samples.map((name,i)=>button(esc(name),'sample:'+i)).join('')+'</div>'+
        '<label>TXT (UTF-8), PDF, DOCX, JPG, JPEG или PNG<input type="file" id="file" accept=".txt,.pdf,.docx,.jpg,.jpeg,.png"></label>'+
        button('Проверить копию','upload','primary')+'</section>');
}
function upload(){
    const file=byId('file').files[0];
    if(!file || !file.size || file.size>5*1024*1024){
        notice('Выберите непустой файл до 5 МБ.',true);
        return;
    }
    if(!/\.(txt|pdf|docx|jpe?g|png)$/i.test(file.name)){
        notice('Поддерживаются TXT, PDF, DOCX, JPG, JPEG и PNG.',true);
        return;
    }
    const reader=new FileReader();
    view.querySelectorAll('button,input').forEach(el=>el.disabled=true);
    reader.onerror=()=>{
        view.querySelectorAll('button,input').forEach(el=>el.disabled=false);
        notice('Ошибка чтения файла.',true);
    };
    reader.onload=()=>{
        if(!byId('file'))return;
        const encoded=reader.result.split(',')[1];
        // Три байта файла кодируются четырьмя символами Base64.
        function sendPart(offset){
            const start=offset/3*4;
            const content=encoded.slice(start,start+512*1024);
            const fields={name:file.name,offset,content};
            if(start+content.length===encoded.length)send('scan',fields,result);
            else send('part',fields,()=>sendPart(data.received));
            if(busy)notice('Загрузка файла: '+Math.floor(100*offset/file.size)+' %');
        }
        sendPart(0);
    };
    reader.readAsDataURL(file);
}
function details(r){
    return '<p>'+esc(r.result)+' · '+r.size+' байт</p><small style="overflow-wrap:anywhere">SHA-256 · '+esc(r.hash)+'</small>';
}
function result(){
    const r=data.scan;
    show(back()+'<section class="stack"><h1>'+esc(r.name)+'</h1>'+details(r)+
        '<p>'+data.types[r.type]+' · '+data.risks[r.risk]+'</p>'+
        button('Изолировать копию','isolateScan','primary')+(data.canSave?button('В журнал','saveScan'):'')+'</section>');
}
function editor(index,origin){
    const row=data.visible[index];
    show(back(origin)+'<section><h1>'+esc(row.name)+'</h1><form id="editor">'+
        '<label>Примечание<textarea name="note" maxlength="500">'+esc(row.note)+'</textarea></label>'+
        '<button class="primary">Сохранить</button></form></section>');
    byId('editor').onsubmit=e=>{
        e.preventDefault();
        send('edit',{index:row.index,note:e.target.elements.note.value},()=>navigate(origin));
    };
}
function noteText(text){
    if(!text)return '';
    if(text.length<=120)return '<p>'+esc(text)+'</p>';
    return '<details class="note"><summary><span>'+esc(text.slice(0,120))+'… Показать полностью</span><b>Свернуть примечание</b></summary><p>'+esc(text)+'</p></details>';
}
function list(mode,success=''){
    const trash=mode==='trash', quarantine=mode==='quarantine', snapshot=mode==='snapshot';
    const title=trash?'Корзина':quarantine?'Карантин':snapshot?'Список активных угроз':'Журнал угроз';
    const f=filters[mode] ||= {name:'',type:-1,state:-1,order:0,reverse:0};
    show(`${back(snapshot?'list':'home')}<div class="row"><h1>${title}</h1>${quarantine?button('Корзина','trash'):''}${mode==='list'?button('Проверить файл','new','primary'):''}</div>
    <section class="stack"><input type="search" aria-label="Поиск по имени файла" id="name" value="${esc(f.name)}" placeholder="Поиск по имени файла">
    <details><summary>Фильтры и сортировка</summary><div class="stack">
    <label>Тип<select id="type"><option value="-1">Все типы</option>${options(data.types,f.type)}</select></label>
    ${mode==='list'?`<label>Состояние<select id="state"><option value="-1">Все состояния</option>${options(data.states,f.state)}</select></label>`:''}
    <label>Сортировка<select id="order">${options(['Имя файла','Тип угрозы','Опасность','Дата','Состояние'],f.order)}</select></label>
    <select aria-label="Порядок" id="reverse">${options(['По возрастанию','По убыванию'],f.reverse)}</select>
    ${button('Сбросить','reset:'+mode)}</div></details></section>
    <p class="muted" id="count"></p><div id="rows"></div>
    <div class="stack">${mode==='list'?button('Сформировать список активных угроз','createSnapshot')+(data.snapshot?button('Открыть сохранённый список','snapshot'):''):''}
    </div>`);
    function display(){
        f.name=byId('name').value;
        f.type=Number(byId('type').value);
        f.state=Number(byId('state')?.value ?? -1);
        f.order=Number(byId('order').value);
        f.reverse=Number(byId('reverse').value);
        requestView('list',{mode,...f},render);
    }
    function render(){
        if(success){notice(success);success="";}
        const rows=data.visible;
        byId('count').textContent=rows.length?'Показано объектов: '+rows.length:'Нет объектов для отображения';
        byId('rows').innerHTML=rows.map((r,n)=>{
            const action=(title,command,style)=>button(title,command+':'+mode+':'+n,style);
            return `<details><summary>${n+1}. ${esc(r.name)}<small class="c${r.state}">${data.states[r.state]} · ${data.types[r.type]} · ${data.risks[r.risk]}</small></summary>
            <p>Обнаружение · ${date(r.date)}<br>Смена состояния · ${date(r.changed)}
            ${quarantine?'<br>Дней в карантине · '+r.days:''}</p>
            ${details(r)}${noteText(r.note)}<div class="actions">
            ${snapshot?'':(r.state===0?action('В карантин','isolate','primary'):r.state===1?action('Восстановить копию','return')+action('В корзину','resolve','danger'):r.state===3?action('Восстановить копию','return'):'')+action('Примечание','edit')}</div></details>`;
        }).join('');
    }
    onFilterChange(display);
    display();
}
function statistics(){
    const chart=(title,names,counts)=>`<section><h2>${title}</h2>${names.map((name,i)=>`<label>${name} · ${counts[i]}<progress max="${data.total||1}" value="${counts[i]}"></progress></label>`).join('')}</section>`;
    show(back()+'<h1>Статистика угроз</h1><p>Всего объектов: '+data.total+'</p>'+chart('По типу угрозы',data.types,data.categories)+chart('По состоянию',data.states,data.counts));
}
function copies(){
    show(back()+'<h1>Резервные копии</h1><p>'+button('Создать копию','backup','primary')+'</p>'+
        (data.copies.map((c,i)=>`<section><b>${c.date}</b><p>Объектов: ${c.count}</p>${button('Восстановить','restore:copies:'+i)}</section>`).join('')||'Копий пока нет'));
}
function historyView(){
    show(back()+`<h1>Журнал действий</h1><section class="stack">
    <input id="query" type="search" aria-label="Поиск по объекту" placeholder="Поиск по объекту">
    <select id="action" aria-label="Действие"><option value="-1">Все действия</option></select>
    <div class="grid"><label>С<input type="date" id="start"></label><label>По<input type="date" id="end"></label></div>
    ${button('Сбросить','history')}</section><div id="events"></div>`);
    function display(){
        const fields={
            query:byId('query').value,
            event:data.actions?.[byId('action').value] || '',
            start:byId('start').value,
            end:byId('end').value
        };
        byId('events').replaceChildren();
        requestView('history',fields,()=>{
            if(byId('action').options.length===1)
                byId('action').insertAdjacentHTML('beforeend',options(data.actions));
            byId('events').innerHTML=data.events.map(([time,name,file])=>
                `<section><small>${esc(time)}</small><p>${esc(name)}<br>${esc(file)}</p></section>`
            ).join('') || 'Нет событий';
        });
    }
    onFilterChange(display);
    display();
}
function navigate(command){
    const [action,mode,position]=command.split(':');
    const index=Number(position);
    switch(action){
    case 'reload': location.reload();break;
    case 'home': home();break;
    case 'add': case 'new': scan();break;
    case 'sample': send('scan',{sample:Number(mode)},result);break;
    case 'upload': upload();break;
    case 'saveScan': send(action,{},()=>list('list'));break;
    case 'isolateScan':
        ask('Изолировать копию «'+data.scan.name+'»?','В карантин',
            ()=>send(action,{},()=>list('quarantine','Копия в карантине')));
        break;
    case 'edit': editor(index,mode);break;
    case 'trash': case 'list': case 'quarantine': case 'snapshot': list(action);break;
    case 'reset': delete filters[mode];list(mode);break;
    case 'login': case 'register': auth(action);break;
    case 'password': auth('password');break;
    case 'logout': send('logout',{},()=>auth('login'));break;
    case 'stats': statistics();break;
    case 'history': historyView();break;
    case 'copies': copies();break;
    case 'backup': send('backup',{},copies);break;
    case 'restore':
        ask('Восстановить журнал от '+data.copies[index].date+'? Текущие записи сохранятся отдельно.',
            'Восстановить',refresh=>send('restore',{index,refresh},copies),'Обновить список активных угроз');
        break;
    case 'createSnapshot': {
        const save=()=>send('snapshot',{},()=>{delete filters.snapshot;list('snapshot');});
        if(data.snapshot)ask('Заменить сохранённый список?','Заменить',save);
        else save();
        break;
    }
    case 'isolate': case 'return': case 'resolve': {
        const row=data.visible[index];
        const state={isolate:1,return:0,resolve:3}[action];
        const labels={0:'Восстановить',1:'В карантин',3:'В корзину'};
        const questions={0:'Восстановить копию',1:'Изолировать копию',3:'Переместить в корзину до конца сеанса'};
        const messages={0:'Копия восстановлена',1:'Копия в карантине',3:'Копия в корзине'};
        ask(questions[state]+' «'+row.name+'»?',labels[state],()=>{
            send('move',{index:row.index,state},()=>list(mode,messages[state]+' · '+row.name));
        });
        break;
    }
    }
}
view.onclick=e=>{
    const button=e.target.closest('button[data-action]');
    if(button&&!busy)navigate(button.dataset.action);
};
auth();
notice('Подключение…');
connect();
