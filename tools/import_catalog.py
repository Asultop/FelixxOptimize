"""Import structured BoosterX 2.4.2.4 descriptions. Never read the script sections."""
import hashlib
import json
import re
import sys
from pathlib import Path

root = Path(sys.argv[1])
out = Path(__file__).resolve().parents[1] / 'packages/AsulCatalog'
# The Markdown export omitted cleanup rules. Read the matching retained resource as data.
if len(sys.argv) > 2:
    cleanup_path = Path(sys.argv[2])
else:
    matches = list((root.parent / '_rea/extracted').glob('*/BoosterX.Resources.Data.Json.CleanUp.json'))
    if len(matches) != 1:
        raise SystemExit('Pass the BoosterX 2.4.2.4 CleanUp.json resource as the second argument.')
    cleanup_path = matches[0]
cleanup_bytes = cleanup_path.read_bytes()
if hashlib.sha256(cleanup_bytes).hexdigest() != '34e57dd26732700e90e67bb179f201029f3c4d89f5a417a6fb9e2307e130f4a1':
    raise ValueError('Unexpected cleanup resource version; review its schema before importing.')
cleanup = {entry['name']: entry for entry in json.loads(cleanup_bytes.decode('utf-8-sig'))}
metadata, commands, probes = [], [], []
# Reviewed tweaks with declarative DWORD/string operations. Compile targets into
# the binary. The public CLI accepts only a catalog id and a named mode.
allowed = set('HAGS|OneDrive|Windows 11通知|交付优化|全局全屏优化（FSO）|加速 Microsoft Edge 启动和后台运行|游戏栏|游戏模式|自动更新地图|鼠标加速|Windows Copilot|Windows移动中心|Windows透明度|“开始”菜单中的提示和新应用|上下文菜单出现的延迟|任务栏菜单中的“结束任务”|加快Windows启动速度|动态照明|在任务栏上显示聊天|在任务栏时钟中显示秒|始终在任务栏显示所有图标|客户体验|小部件|开始菜单中的推荐应用|新闻与兴趣|旧照片查看器|旧电源选择菜单|显示任务视图按钮|显示最近和常用项目|桌面背景压缩|粘滞键|网站访问语言列表|聚光灯|跟踪最近打开的文档|输入反馈|隐藏最常用的应用程序|降低后台 Raw Input 事件的频率'.split('|'))

allowed.update('UWP应用程序在后台运行|全局通知|商店应用程序的自动更新|系统启动时自动更新驱动程序|减少视觉效果|外观|Wi-Fi感知|Windows 10风格的上下文菜单|在“创建”菜单中添加脚本和 REG 文件|锁屏|搜索中的互联网结果|文本和手写输入收集|活动记录|电源限制|LargeSystemCache|KeyboardDataQueueSize|MouseDataQueueSize|SystemResponsiveness|NetworkThrottlingIndex|Win32PrioritySeparation|锁定中断路由|8.3文件名约定|打印服务|索引|SysMain（预取，Superfetch...）'.split('|'))

reviewed_registry = {
    '注册表/NTFS最后访问更新时间',
    '注册表/更新存储',
    '注册表/自动维护',
    '自定义/开始菜单中的推荐应用_2',
    '自定义/步骤记录器',
    '应用程序移除/防止自动安装MS Teams',
    '遥测/退出Windows隐私同意',
    '遥测/应用程序影响遥测',
    '注册表/计划诊断',
}
reviewed_tasks = {
    '任务/与 HDD 相关的任务',
    '任务/Windows Insider 任务（Flighting）',
    '任务/诊断任务',
    '遥测/提高性能的应用程序提醒',
    '遥测/应用程序影响遥测代理任务',
    '遥测/CEIP 任务',
    '遥测/CEIP 数据更新器',
}

def fields(row):
    return [c.strip().strip('`') for c in row.strip('|').split('|')]

def record(*cells):
    return '{' + ', '.join(json.dumps(str(c), ensure_ascii=False) for c in cells) + '},\n'

for path in sorted(root.glob('*/*/fun.md')):
    category, name = path.relative_to(root).parts[:2]
    key = category + '/' + name
    text = path.read_text('utf-8-sig').split('```', 1)[0]
    def field(label):
        match=re.search(r'^\| '+re.escape(label)+r' \| (.*?) \|$',text,re.M)
        return match[1].strip('*`') if match else ''
    title=field('显示名称') or name
    source_type=field('控件类型')
    icon=field('图标') or category
    section=re.search(r'^## 功能说明\s*\n(.*?)(?=\n##|\Z)',text,re.M|re.S)
    simple=re.search(r'^- \*\*[^\n]*?SimpleDesc\*\*[：:]([^\n]+)',text,re.M)
    detail=' '.join(section[1].split('**英文原文**')[0].split()) if section else ''
    if not detail and simple: detail=simple[1].strip()
    if not detail:
        extra=re.search(r'^- \*\*[^\n]*?Desc\*\*[：:]([^\n]+)',text,re.M)
        detail=extra[1].strip() if extra else ''
    summary=simple[1].strip() if simple else detail
    mode_labels=''
    raw_id=''
    subcategory = field('子分类').split('（`')[0].strip()
    internal_name = field('内部名称') or field('NVAPI 设置名（英文）') or field('内部 ID')
    rows = re.findall(r'^\| \d+ \| .*$', text, re.M)
    modes = sorted(set(re.findall(r'^- \*\*([A-Z0-9_]+)（', text, re.M)))
    compiled = []
    try:
        privacy = category == '遥测' and (name.startswith(('应用程序对','应用程序与')) or name in {'定向广告和营销','传感器','Windows位置服务','云同步','Visual Studio遥测','Net 远程监控','PowerShell 远程监控'})
        if not rows or not (key in reviewed_registry or privacy or name in allowed and category in ('基础','自定义','注册表','占位','中断')):
            raise ValueError()
        for row in rows:
            _, kind, target, variants = fields(row)
            kind = re.search(r'`(REG|REG_SZ|REG_BINARY)`\)$', kind)
            target = re.fullmatch(r'(.*?)` → `(.*)', target)
            if not kind or not target:
                raise ValueError()
            address, value_name = target.groups()
            address = address.replace('HKEY_LOCAL_MACHINE\\','HKLM\\').replace('HKEY_CURRENT_USER\\','HKCU\\')
            if value_name == '/ve': value_name=''
            if not address.startswith(('HKLM\\','HKCU\\')) or value_name.startswith('/'):
                raise ValueError()
            by_mode = {}
            for part in variants.split('<br>'):
                found = re.fullmatch(r'\*\*([A-Z/]+)\*\* → `([^`]*)`?', part)
                if not found:
                    raise ValueError()
                val = found[2]
                if val == 'Null（删除）': val = '~'
                elif kind[1] == 'REG':
                    labeled=': ' in val
                    val=val.split(': ')[-1]
                    # Queue size and MMCSS combo payloads are hex in the export.
                    base=16 if value_name == 'NtfsDisableLastAccessUpdate' or re.search('[a-fA-Fx]',val) or labeled and category=='占位' else 10
                    val=str(int(val,base))
                    if not 0<=int(val)<=0xffffffff: raise ValueError()
                elif kind[1]=='REG_SZ' and name=='上下文菜单出现的延迟': val=val.split(': ')[-1]
                elif kind[1]=='REG_BINARY': val=bytes.fromhex(val).hex()
                by_mode.update(dict.fromkeys(found[1].split('/'),val))
            if value_name=='Start' and address.startswith('HKLM\\SYSTEM\\CurrentControlSet\\Services\\'):
                compiled.append(('Windows 服务',address.split('\\')[-1],'SERVICE',by_mode))
            else: compiled.append((address,value_name,kind[1],by_mode))
        common = sorted(set.intersection(*(set(c[3]) for c in compiled)))
        if not common: raise ValueError()
        for mode in common:
            for address,n,k,values in compiled:
                commands.append(record(key,mode,address,n,k,values[mode]))
        modes = common
        reason = ''
    except ValueError:
        reason = '原始条目未定义操作' if not rows else '仅供查阅 · 此操作尚无本地执行器'
    if category == '电源管理' and name in {'平衡','高性能','节能','最大性能'}:
        guid=re.search(r'方案 `([0-9a-f-]{36})`',rows[0])[1]
        modes,reason=['ACTIVATE'],''
        commands.append(record(key,'ACTIVATE','Windows 电源管理','活动方案','POWER','{'+guid+'}'))
    if key in reviewed_tasks or category == '任务' and name in {'XBOX','地图和位置','Microsoft 同步','安装和卸载语言','自动性能检查','清理任务','远程控制','分析任务','通知任务','自动检测代理'}:
        steps=[]
        for row in rows:
            _,kind,target,variants=fields(row)
            if '(`TASK`)' not in kind: break
            step={}
            for mask,v in re.findall(r'\*\*([A-Z/]+)\*\* → `(Enable|Disable)',variants):
                step.update(dict.fromkeys(mask.split('/'),v))
            steps.append((target,step))
        else:
            if steps:
                modes=sorted(set.intersection(*(set(step) for _,step in steps)))
                if modes:
                    reason=''
                    for mode in modes:
                        commands.extend(record(key,mode,'Windows 任务计划','\\'+target.lstrip('\\'),'TASK',step[mode]) for target,step in steps)
    if not rows: modes=[]
    if reason and rows:
        kinds=sorted(set(re.findall(r'\(`(\w+)`\) \|', '\n'.join(rows))))
        reason+='（'+', '.join(kinds)+'）' if kinds else ''
    editor='toggle' if source_type=='DOUBLE' and {'ON','OFF'}<=set(modes) else 'combo'
    function='、'.join(dict.fromkeys(re.findall(r'\(`(\w+)`\) \|','\n'.join(rows))))
    if not reason and compiled:
        names=list(dict.fromkeys(n or '(默认值)' for _,n,_,_ in compiled))
        function=function+' · '+', '.join(names)
    if source_type=='CUSTOM_VALUE' and not reason: editor='input'
    if category=='NVIDIA':
        raw_id=field('NVAPI 设置 ID')
        pairs=re.findall(r'^\| (.*?) \| `(0x[0-9A-Fa-f]+)` \|$',text.split('## 调整项')[1],re.M)
        choices=dict((v,k) for k,v in pairs)
        modes=list(choices); mode_labels='\n'.join(choices.values());reason='';function='NVIDIA 全局驱动配置 · '+raw_id
        editor='combo' if choices else 'input'
        if len(choices)==2 and set(choices.values())=={'开启','关闭'}:
            editor='toggle'; modes=['ON' if label=='开启' else 'OFF' for label in choices.values()]
        for mode,value in zip(modes,choices): commands.append(record(key,mode,'NVIDIA DRS',raw_id,'NVDRS',str(int(value,16))))
    elif category=='BIOS':
        choices=re.findall(r'`([^`]+)`',next(line for line in text.splitlines() if line.startswith('| 可选值 |')))
        modes=['ON','OFF'] if choices==['Enabled','Disabled'] else choices; editor='toggle' if modes==['ON','OFF'] else 'combo';reason='需厂商固件接口';function='AMI BIOS · '+field('BIOS 键名')
    elif category=='清理':
        spec = cleanup.pop(internal_name)
        modes, editor = ['SELECT'], 'action'
        function = field('处理器类型').replace('`', '')
        paths = spec.get('paths', [])
        if paths:
            reason = '文件清理仅供预演'
            lines = ['目录', *paths]
            for attr, label in [('searchPattern', '匹配'), ('excludePatterns', '排除'),
                                ('minAgeDays', '最短文件年龄（天）'), ('includeInsideFolders', '包含子目录'),
                                ('deleteEmptyDirectories', '移除空目录'), ('requiredProcessesClosed', '需要关闭'),
                                ('requiredServices', '相关服务'), ('serviceMode', '所需服务状态'),
                                ('minimumWindowsBuild', '最低 Windows 构建'), ('riskLevel', '来源风险等级')]:
                if attr in spec:
                    v = spec[attr]
                    if isinstance(v, list): v = '、'.join(v)
                    if isinstance(v, bool): v = '是' if v else '否'
                    lines.append(f'{label}：{v}')
            function += '\n' + '\n'.join(lines)
        else:
            reason = '专用清理处理器仅供预演，资源未列出目标'
    if not detail: raise ValueError('Missing description: '+key)
    if reason:
        for row in rows:
            match=re.search(r'\(`(REG|REG_SZ|REG_BINARY)`\) \| `(HKLM|HKCU|HKEY_LOCAL_MACHINE|HKEY_CURRENT_USER)\\([^`]+)` → `([^`]+)`',row)
            if match:
                kind,hive,subkey,value=match.groups();hive={'HKEY_LOCAL_MACHINE':'HKLM','HKEY_CURRENT_USER':'HKCU'}.get(hive,hive)
                probes.append(record(key,hive+'\\'+subkey,'' if value=='/ve' else value,kind))
    metadata.append(record(key,category,title,detail,','.join(modes),reason,editor,summary,icon,function,mode_labels,raw_id,subcategory,internal_name))

if cleanup:
    raise ValueError('Unmatched cleanup definitions: ' + ', '.join(cleanup))

service_ids=set()
for line in (root/'服务/服务清单.md').read_text('utf-8').splitlines():
    if re.match(r'^\| \d+ \|',line):
        index,name,default,w10,w11,note=fields(line)
        key="服务/"+name
        if key in service_ids: key += "#"+index
        service_ids.add(key)
        modes,reason='','服务清单 · 参考值'
        if w10 == w11 == '—' and name in {'Fax','MapsBroker','Spooler','SysMain','WSearch','PhoneSvc','Themes','PrintNotify','XblGameSave','XboxNetApiSvc','XboxGipSvc','BTAGService','BthAvctpSvc','bthserv','NahimicService','stisvc','SensorService','SensorDataService','FrameServer','LGHUBUpdaterService'}:
            modes,reason='AUTO,MANUAL,DISABLED,DEFAULT',''
            for mode,val in zip(modes.split(','),['2','3','4',re.search(r'\((\d)\)',default)[1]]):
                commands.append(record(key,mode,'Windows 服务',name,'SERVICE',val))
        elif w10 == w11 == '—' and (default in {'Auto(2)','Manual(3)'} or
              default == 'Disabled(4)' and name in {'AppVClient','DialogBlockingService','NetTcpPortSharing',
              'RemoteAccess','RemoteRegistry','shpamsvc','ssh-agent','tzautoupdate','UevAgentService'}):
            modes,reason='DEFAULT',''
            commands.append(record(key,'DEFAULT','Windows 服务',name,'RESTORE_SERVICE',default[-2]))
        elif '是' in (w10,w11): reason='导出标记 Windows 10 或 11 阻止修改；仅供查阅'
        elif default in {'System(1)','Boot(0)'}: reason='启动驱动程序；仅供查阅'
        metadata.append(record(key,'服务' ,name,f'默认启动方式 {default}。Windows 10 阻止：{w10}，Windows 11 阻止：{w11}。 {note}',modes,reason,'combo',f'默认启动方式 {default}。','Service','Windows 服务启动方式','',''))
pro=(root/'PRO功能/README.md').read_text('utf-8').split('## 2.')[1].split('## 3.')[0]
for line in pro.splitlines():
    if line.startswith('| ') and not line.startswith(('| 功能 |','| ---')):
        name,_,desc=fields(line)
        metadata.append(record('PRO/'+name,'PRO 功能',name,desc,'','BoosterX 在线或专属功能','info',desc,'Cloud','BoosterX PRO','',''))
for filename,lines in [('options.inc',metadata),('operations.inc',commands),('probes.inc',probes)]:
    (out/filename).write_text('// Generated by tools/import_catalog.py\n'+''.join(lines),encoding='utf-8',newline='\n')
print(len(metadata),'entries;',len(commands),'mode operations')
