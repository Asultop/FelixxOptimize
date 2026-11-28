"""Import structured BoosterX 2.4.2.4 descriptions. Never read the script sections."""
import json
import re
import sys
from pathlib import Path

root = Path(sys.argv[1])
out = Path(__file__).resolve().parents[1] / 'packages/AsulCatalog'
metadata, commands = [], []
# Reviewed tweaks with declarative DWORD/string operations. Compile targets into
# the binary. The public CLI accepts only a catalog id and a named mode.
allowed = set('HAGS|OneDrive|Windows 11通知|交付优化|全局全屏优化（FSO）|加速 Microsoft Edge 启动和后台运行|游戏栏|游戏模式|自动更新地图|鼠标加速|Windows Copilot|Windows移动中心|Windows透明度|“开始”菜单中的提示和新应用|上下文菜单出现的延迟|任务栏菜单中的“结束任务”|加快Windows启动速度|动态照明|在任务栏上显示聊天|在任务栏时钟中显示秒|始终在任务栏显示所有图标|客户体验|小部件|开始菜单中的推荐应用|新闻与兴趣|旧照片查看器|旧电源选择菜单|显示任务视图按钮|显示最近和常用项目|桌面背景压缩|粘滞键|网站访问语言列表|聚光灯|跟踪最近打开的文档|输入反馈|隐藏最常用的应用程序|降低后台 Raw Input 事件的频率'.split('|'))

allowed.update('减少视觉效果|外观|Wi-Fi感知|Windows 10风格的上下文菜单|在“创建”菜单中添加脚本和 REG 文件|锁屏|搜索中的互联网结果|文本和手写输入收集|活动记录|电源限制|LargeSystemCache|KeyboardDataQueueSize|MouseDataQueueSize|SystemResponsiveness|NetworkThrottlingIndex|Win32PrioritySeparation|锁定中断路由|8.3文件名约定|打印服务|索引|SysMain（预取，Superfetch...）'.split('|'))

def fields(row):
    return [c.strip().strip('`') for c in row.strip('|').split('|')]

def record(*cells):
    return '{' + ', '.join(json.dumps(str(c), ensure_ascii=False) for c in cells) + '},\n'

for path in sorted(root.glob('*/*/fun.md')):
    category, name = path.relative_to(root).parts[:2]
    key = category + '/' + name
    text = path.read_text('utf-8-sig').split('```', 1)[0]
    detail = re.search(r'^## 功能说明\s*\n(.*?)(?=\n##|\Z)', text, re.M | re.S)
    detail = ' '.join(detail[1].split()) if detail else ''
    rows = re.findall(r'^\| \d+ \| .*$', text, re.M)
    modes = sorted(set(re.findall(r'^- \*\*([A-Z0-9_]+)（', text, re.M)))
    compiled = []
    try:
        privacy = category == '遥测' and (name.startswith(('应用程序对','应用程序与')) or name in {'定向广告和营销','传感器','Windows位置服务','云同步','Visual Studio遥测','Net 远程监控','PowerShell 远程监控'})
        if not rows or not (privacy or name in allowed and category in ('基础','自定义','注册表','占位','中断')):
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
                    base=16 if re.search('[a-fA-Fx]',val) or labeled and category=='占位' else 10
                    val=str(int(val,base))
                    if not 0<=int(val)<=0xffffffff: raise ValueError()
                elif kind[1]=='REG_BINARY': val=bytes.fromhex(val).hex()
                by_mode.update(dict.fromkeys(found[1].split('/'),val))
            if value_name=='Start' and name in {'打印服务','索引','SysMain（预取，Superfetch...）'}:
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
    if category == '任务' and name in {'XBOX','地图和位置','Microsoft 同步','安装和卸载语言','自动性能检查','清理任务','远程控制','分析任务','通知任务','自动检测代理'}:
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
    metadata.append(record(key,category,name,detail or '导出中未提供说明。',','.join(modes),reason))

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
        elif w10 == w11 == '—' and default in {'Auto(2)','Manual(3)'}:
            modes,reason='DEFAULT',''
            commands.append(record(key,'DEFAULT','Windows 服务',name,'RESTORE_SERVICE',default[-2]))
        elif '是' in (w10,w11): reason='导出标记 Windows 10 或 11 阻止修改；仅供查阅'
        elif default in {'System(1)','Boot(0)'}: reason='启动驱动程序；仅供查阅'
        metadata.append(record(key,'服务' ,name,f'默认启动方式 {default}。Windows 10 阻止：{w10}，Windows 11 阻止：{w11}。 {note}',modes,reason))
pro=(root/'PRO功能/README.md').read_text('utf-8').split('## 2.')[1].split('## 3.')[0]
for line in pro.splitlines():
    if line.startswith('| ') and not line.startswith(('| 功能 |','| ---')):
        name,_,desc=fields(line)
        metadata.append(record('PRO/'+name,'PRO 功能',name,desc,'','BoosterX 在线或专属功能'))
for filename,lines in [('options.inc',metadata),('operations.inc',commands)]:
    (out/filename).write_text('// Generated by tools/import_catalog.py\n'+''.join(lines),encoding='utf-8',newline='\n')
print(len(metadata),'entries;',len(commands),'mode operations')
