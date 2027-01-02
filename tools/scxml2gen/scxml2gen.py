# Copyright (C) 2021 Ihor Krechetov
# Distributed under MIT license. See file LICENSE for details

import os
import re
import sys
import tempfile
import xml.etree.ElementTree as ET
import argparse

# ==========================================================================================================
STATETYPE_INITIAL = "initial"
STATETYPE_FINAL = "final"
STATETYPE_HISTORY = "history"
STATETYPE_REGULAR = "regular"

TIMER_EVENT_PREFIX = "ON_TIMER_"

# reserved words of C++ up to C++20
CPP_KEYWORDS = frozenset("""alignas alignof and and_eq asm auto bitand bitor bool break case catch char char8_t char16_t
    char32_t class compl concept const const_cast consteval constexpr constinit continue co_await co_return co_yield
    decltype default delete do double dynamic_cast else enum explicit export extern false float for friend goto if
    inline int long mutable namespace new noexcept not not_eq nullptr operator or or_eq private protected public
    register reinterpret_cast requires return short signed sizeof static static_assert static_cast struct switch
    template this thread_local throw true try typedef typeid typename union unsigned using virtual void volatile
    wchar_t while xor xor_eq""".split())

# ==========================================================================================================
# FUNCTIONS
def isStateActionDefinition(identifier):
    # lobster-trace: HSMCPP.SWR_HSM_210
    isAction = False
    actionFunc = ""
    actionArgs = []
    p = re.compile("^(start_timer|stop_timer|restart_timer|transition)\((.*)\)$")
    m = p.match(identifier)
    if m is not None:
        isAction = True
        actionFunc = m.group(1).strip(' \r\n\t')
        actionArgs = m.group(2).strip(' \r\n\t').split(',')
    return (isAction, actionFunc, actionArgs)


def validateIdentifier(identifier):
    # lobster-trace: HSMCPP.SWR_HSM_171
    isCorrect = False
    p = re.compile("[a-zA-Z_][a-zA-Z0-9_]*")
    if p.fullmatch(identifier) is None:
        print(f"ERROR: <{identifier}> is not a valid C++ identifier (only digits, underscores, lowercase and uppercase Latin letters are permitted)")
        sys.exit(3)
    elif identifier in CPP_KEYWORDS:
        print(f"ERROR: <{identifier}> is not a valid C++ identifier (it is a C++ keyword)")
        sys.exit(3)
    else:
        isCorrect = True
    return isCorrect


def getTag(str):
    # lobster-exclude: XML namespace stripping helper, realizes no requirement on its own
    tag = str
    if "}" in tag:
        tag = str.partition("}")[2]
    return tag


def getCallbackName(elem):
    # lobster-trace: HSMCPP.SWR_HSM_118
    # lobster-trace: HSMCPP.SWR_HSM_179
    # lobster-trace: HSMCPP.SWR_HSM_209
    callback = None
    if elem is not None:
        if (getTag(elem.tag) == "onentry") or (getTag(elem.tag) == "onexit"):
            foundScript = False
            # we can have multiple script objects defined (for callback and state actions)
            for elemCallback in xmlFindAll(elem, "script"):
                if elemCallback.text is not None:
                    foundScript = True
                    if isStateActionDefinition(elemCallback.text)[0] is False:
                        if callback is None:
                            callback = elemCallback.text
                        else:
                            print(f"WARNING: skipping callback script <{elemCallback.text}> in {getTag(elem.tag)} element "
                                  f"(only the first callback script <{callback}> is used)\n{dumpXmlElement(elem)}")
            if foundScript is False:
                print(f"WARNING: skipping {getTag(elem.tag)} element because it doesn't have callback defined "
                      f"(<script> element is not defined or has empty value)\n{dumpXmlElement(elem)}")
        elif (getTag(elem.tag) == "invoke"):
            if "srcexpr" in elem.attrib:
                callback = elem.attrib["srcexpr"]
            else:
                print(f"WARNING: skipping {getTag(elem.tag)} element (srcexpr attribute is not defined)"
                      f"\n{dumpXmlElement(elem)}")
        elif getTag(elem.tag) == "script":
            if elem.text is not None:
                callback = elem.text
            else:
                print(f"WARNING: skipping {getTag(elem.tag)} element (doesnt have any value)\n{dumpXmlElement(elem)}")
        elif (getTag(elem.tag) == "transition") and ("cond" in elem.attrib):
            temp = elem.attrib["cond"].split(" is ")
            if len(temp) == 2:
                callback = [temp[0].strip(" \t"), temp[1].strip(" \t").lower()]
            elif len(temp) == 1:
                callback = [temp[0].strip(" \t"), "true"]
            else:
                print(f"ERROR: invalid 'cond' value (format: '<callback> is {{ true | false }}'): {elem.attrib['cond']}")
                sys.exit(3)

    if callback is not None:
        if type(callback) is list:
            validateIdentifier(callback[0])
            if (callback[1] != "true") and (callback[1] != "false"):
                print(f"ERROR: invalid 'cond' value (format: '<callback> is {{ true | false }}'): {elem.attrib['cond']}")
                sys.exit(3)
        else:
            validateIdentifier(callback)

    return callback


def getStateActions(elem):
    # lobster-trace: HSMCPP.SWR_HSM_186
    # lobster-trace: HSMCPP.SWR_HSM_210
    actions = {}
    nodes = ["onentry", "onexit"]
    p = re.compile("^(start_timer|stop_timer|restart_timer|transition)\((.*)\)$")

    for nodeName in nodes:
        curNode = xmlFind(elem, nodeName)
        curActions = []
        if curNode is not None:
            for curScript in xmlFindAll(curNode, "script"):
                if curScript.text is not None:
                    actionInfo = isStateActionDefinition(curScript.text)
                    if actionInfo[0] is True:
                        # first argument is the timer name or the event name
                        validateIdentifier(actionInfo[2][0].strip())
                        curActions.append({"action": actionInfo[1], "args": actionInfo[2]})
        if len(curActions) > 0:
            actions[nodeName + "_actions"] = curActions
    if len(actions) == 0:
        actions = None

    return actions


def getStateEnumValue(genVars, name):
    # lobster-exclude: string-formatting helper for enum references in generated code
    return f"{genVars['ENUM_STATES']}::{name}"


def getEventEnumValue(genVars, name):
    # lobster-exclude: string-formatting helper for enum references in generated code
    return f"{genVars['ENUM_EVENTS']}::{name}"


def dumpXmlElement(elem):
    # lobster-exclude: diagnostic text helper, serializes an element for messages
    return ET.tostring(elem).decode()


# NOTE: find, findall don't work correctly in versions prior to 3.8 (https://bugs.python.org/issue28238)
def xmlFind(node, tag):
    # lobster-exclude: generic XML child lookup helper (workaround for ElementTree namespace handling)
    res = None
    for child in node:
        if getTag(child.tag) == tag:
            res = child
            break
    return res


def xmlFindAll(node, tag):
    # lobster-exclude: generic XML child lookup helper (workaround for ElementTree namespace handling)
    for child in node:
        if getTag(child.tag) == tag:
            yield child


def parseScxmlStates(parentElement, rootDir, namePrefix):
    # lobster-trace: HSMCPP.SWR_HSM_175
    # lobster-trace: HSMCPP.SWR_HSM_172
    # lobster-trace: HSMCPP.SWR_HSM_174
    # lobster-trace: HSMCPP.SWR_HSM_087
    # lobster-trace: HSMCPP.SWR_HSM_088
    # lobster-trace: HSMCPP.SWR_HSM_116
    # lobster-trace: HSMCPP.SWR_HSM_118
    # lobster-trace: HSMCPP.SWR_HSM_179
    # lobster-trace: HSMCPP.SWR_HSM_182
    # lobster-trace: HSMCPP.SWR_HSM_183
    # lobster-trace: HSMCPP.SWR_HSM_184
    # lobster-trace: HSMCPP.SWR_HSM_185
    # lobster-trace: HSMCPP.SWR_HSM_197
    # lobster-trace: HSMCPP.SWR_HSM_198
    # lobster-trace: HSMCPP.SWR_HSM_199
    # lobster-trace: HSMCPP.SWR_HSM_211
    nodesWithChildren = ["state", "parallel", "include"]
    stateNodes = nodesWithChildren + ["final", "history"]
    states = []
    initialStates = []
    initialStatesTransitions = {}

    # entry point can be defined in multiple ways:
    #  - as "initial" attribute of <state> node
    #  - as <initial> with node with transitions inside of <state>
    if "initial" in parentElement.attrib:
        initialStates = [namePrefix + parentElement.attrib["initial"]]
    else:
        initialTransition = xmlFind(parentElement, "initial")
        if (initialTransition is not None):
            for initialTransition in xmlFindAll(initialTransition, "transition"):
                if "target" in initialTransition.attrib:
                    initialStateName = namePrefix + initialTransition.attrib["target"]
                    initialStates.append(initialStateName)

                    if any(value in initialTransition.attrib for value in ["event", "cond"]):
                        transitionInfo = {}

                        if "event" in initialTransition.attrib:
                            transitionInfo["event"] = initialTransition.attrib["event"]
                            validateIdentifier(transitionInfo["event"])
                        if "cond" in initialTransition.attrib:
                            transitionInfo["condition"] = getCallbackName(initialTransition)

                        if initialStateName not in initialStatesTransitions:
                            initialStatesTransitions[initialStateName] = []
                        initialStatesTransitions[initialStateName].append(transitionInfo)

            if len(initialStates) == 0:
                print(f"ERROR: <initial> element doesn't have transition defined or that transition "
                      f"doesnt have target (parent state [{parentElement.attrib.get('id', 'scxml')}])\n{dumpXmlElement(parentElement)}")
                sys.exit(3)

    # default initial state: first child state in document order (a final state cannot be initial; parallel states enter all children;
    # composed parents get their initial state from the included file)
    if (len(initialStates) == 0) and (getTag(parentElement.tag) != "parallel") \
            and ('src' not in parentElement.attrib) and (xmlFind(parentElement, "include") is None):
        for curChild in parentElement:
            if (getTag(curChild.tag) in ["state", "parallel"]) and ("id" in curChild.attrib):
                initialStates = [namePrefix + curChild.attrib["id"]]
                break

    if 'src' in parentElement.attrib:
        includePath = os.path.join(rootDir, parentElement.attrib['src'])
        print(f"-- INCLUDE: {includePath}")
        subScxml = parseScxml(includePath, namePrefix + parentElement.attrib['id'] + "__")

        if subScxml is not None:
            states += subScxml
        else:
            print(f"ERROR: can't load included file: <{parentElement.attrib['src']}>")
            sys.exit(4)

    for curNode in stateNodes:
        for curState in xmlFindAll(parentElement, curNode):
            if getTag(curState.tag) in stateNodes:
                if getTag(curState.tag) == "include":
                    if 'href' in curState.attrib:
                        newPrefix = namePrefix
                        includePath = os.path.join(rootDir, curState.attrib['href'])
                        print(f"-- INCLUDE: {includePath}")

                        # add prefix only if xi:include is wrapped inside a state with no other items inside
                        if ('id' in parentElement.attrib) and (xmlFind(parentElement, "state") is None) and (len(list(xmlFindAll(parentElement, "include"))) == 1):
                            newPrefix += parentElement.attrib['id'] + "__"
                        elif 'id' in parentElement.attrib:
                            print(f"WARNING: parent state({parentElement.attrib['id']}) of xi:include has other child states. State names will not be prefixed")
                        subScxml = parseScxml(includePath, newPrefix)

                        if subScxml is not None:
                            states += subScxml
                        else:
                            print(f"ERROR: failed to load included file: [{includePath}]")
                            sys.exit(4)
                    else:
                        print(f"ERROR: include statement doesn't have href attribute defined\n{dumpXmlElement(curState)}")
                        sys.exit(5)
                else:
                    newState = {"id": namePrefix + curState.attrib["id"],
                                "type": STATETYPE_REGULAR,
                                "transitions": []}
                    validateIdentifier(newState["id"])

                    if getTag(curState.tag) == "parallel":
                        newState["parallel"] = True

                    if getTag(curState.tag) == "final":
                        newState["type"] = STATETYPE_FINAL
                        if "event" in curState.attrib:
                            newState["final_event"] = curState.attrib["event"]
                            validateIdentifier(newState["final_event"])

                    if getTag(curState.tag) == "history":
                        newState["type"] = STATETYPE_HISTORY
                        newState["history_type"] = curState.attrib.get("type", "shallow")

                    if (getTag(parentElement.tag) == "parallel") or (newState['id'] in initialStates):
                        newState["type"] = STATETYPE_INITIAL
                        if newState['id'] in initialStatesTransitions:
                            newState["initial_state_transitions"] = initialStatesTransitions[newState['id']]

                    onentry = getCallbackName(xmlFind(curState, "onentry"))
                    onexit = getCallbackName(xmlFind(curState, "onexit"))
                    invoke = getCallbackName(xmlFind(curState, "invoke"))
                    actions = getStateActions(curState)

                    if onentry is not None:
                        newState["onentry"] = onentry
                    if onexit is not None:
                        newState["onexit"] = onexit
                    if invoke is not None:
                        newState["onstate"] = invoke
                    if actions is not None:
                        newState["actions"] = actions

                    for curTransition in xmlFindAll(curState, "transition"):
                        if "event" in curTransition.attrib:
                            newTransition = {"event": curTransition.attrib["event"]}
                            validateIdentifier(newTransition["event"])

                            if "target" in curTransition.attrib:
                                newTransition["target"] = namePrefix + curTransition.attrib["target"]
                            else:
                                newTransition["target"] = newState["id"]

                            if "cond" in curTransition.attrib:
                                newTransition["condition"] = getCallbackName(curTransition)

                            transitionCallback = getCallbackName(xmlFind(curTransition, "script"))
                            if transitionCallback is not None:
                                newTransition["callback"] = transitionCallback
                            # TODO: add support for script actions to transitions

                            # use external transitions by default
                            if "type" in curTransition.attrib:
                                newTransition["type"] = curTransition.attrib["type"]
                            else:
                                newTransition["type"] = "external"

                            newState["transitions"].append(newTransition)
                        elif (getTag(curState.tag) == "history") and ("target" in curTransition.attrib):
                            # default transition of a history state: only target and callback are used
                            newTransition = {"target": namePrefix + curTransition.attrib["target"]}
                            transitionCallback = getCallbackName(xmlFind(curTransition, "script"))
                            if transitionCallback is not None:
                                newTransition["callback"] = transitionCallback
                            newState["transitions"].append(newTransition)
                        else:
                            print(f"WARNING: transition without event was skipped because it's not supported by hsmcpp\n{dumpXmlElement(curTransition)}")

                    for nodeName in nodesWithChildren:
                        if (xmlFind(curState, nodeName) is not None) or ('src' in curState.attrib):
                            newState["states"] = parseScxmlStates(curState, rootDir, namePrefix)
                            break
                    states.append(newState)

    # initial states (attribute or <initial> transitions) must be direct children (composed states are
    # prefixed, so skip parents which get children from another file)
    if ('src' not in parentElement.attrib) and (xmlFind(parentElement, "include") is None):
        childIds = [curChild["id"] for curChild in states]
        for curTarget in initialStates:
            if curTarget not in childIds:
                print(f"ERROR: initial state <{curTarget}> is not a child state of <{parentElement.attrib.get('id', 'scxml')}>"
                      f"\n{dumpXmlElement(parentElement)}")
                sys.exit(3)
    return states


# NOTE: example of structure returned by parseScxml
# hsm = [
#            {
#                "id": "Red",
#                "type": "initial|history|final|regular"
#                "initial_state": true|false,
#                "final_event": "event_1", # optional
#                "initial_state_transitions": [
#                   {
#                        "event": "event_1",
#                        "condition": ["checkYellowTransition", "true"]
#                    }
#                ],
#                "onstate": "",
#                "onentry": "",
#                "onexit": "",
#                "actions": {
#                   "onentry_actions": [
#                       {"action": "start_timer", "args": [TIMER1, 1000, false]},
#                       {"action": "stop_timer", "args": [TIMER1]},
#                       {"action": "restart_timer", "args": [TIMER1]},
#                       {"action": "transition", "args": [EVENT1, arg1, ...]},
#                   ],
#                   "onexit_actions": [ ... ],
#                }
#                "transitions": [
#                    {
#                        "event": "NEXT_STATE",
#                        "target": "Yellow",
#                        "condition": ["checkYellowTransition", "true"],
#                        "callback": "onTransition"
#                    }
#                ],
#                "states": [...]
#            }
#       ]
# files currently being parsed (used to detect files which include themselves)
_parsingStack = []


def parseScxml(path, namePrefix = ""):
    # lobster-trace: HSMCPP.SWR_HSM_177
    # lobster-trace: HSMCPP.SWR_HSM_087
    # lobster-trace: HSMCPP.SWR_HSM_167
    # lobster-trace: HSMCPP.SWR_HSM_174
    hsm = None
    realPath = os.path.realpath(path)

    if realPath in _parsingStack:
        print(f"ERROR: file includes itself (include cycle): [{path}]")
    elif os.path.exists(path):
        pathDir = os.path.dirname(path)
        rootScxml = None
        try:
            rootScxml = ET.parse(path).getroot()
        except ET.ParseError as err:
            print(f"ERROR: malformed XML in [{path}]: {err}")
        except (OSError, UnicodeDecodeError) as err:
            print(f"ERROR: can't read file [{path}]: {err}")

        # TODO: check if other namespaces are possible
        if rootScxml is None:
            pass
        elif ("{http://www.w3.org/2005/07/scxml}scxml" == rootScxml.tag) or ("scxml" == getTag(rootScxml.tag)):
            if "initial" in rootScxml.attrib:
                initialState = namePrefix + rootScxml.attrib["initial"]
            else:
                initialState = ""
            _parsingStack.append(realPath)
            try:
                states = parseScxmlStates(rootScxml, pathDir, namePrefix)
            finally:
                _parsingStack.pop()
            isCorrectInitialState = False

            for curState in states:
                if curState['id'] == initialState:
                    curState["type"] = STATETYPE_INITIAL
                    curState['initial_state'] = True
                    isCorrectInitialState = True
                    break

            if (isCorrectInitialState == True) or (len(initialState) == 0):
                hsm = states
            else:
                print(f"ERROR: incorrect initial state set for HSM: {initialState} [{path}]")
        else:
            print(f"ERROR: not an SCXML document: [{path}]")
    else:
        print(f"ERROR: file not found: [{path}]")
    return hsm


def iterStates(states):
    for curState in states:
        yield curState
        if "states" in curState:
            yield from iterStates(curState["states"])


def validateModel(hsm, scxmlPath):
    # lobster-trace: HSMCPP.SWR_HSM_91
    # lobster-trace: HSMCPP.SWR_HSM_172
    # lobster-trace: HSMCPP.SWR_HSM_173
    # lobster-trace: HSMCPP.SWR_HSM_176
    errors = []
    knownIds = set()

    for curState in iterStates(hsm):
        if curState["id"] in knownIds:
            errors.append(f"ERROR: state <{curState['id']}> is defined more than once [{scxmlPath}]")
        knownIds.add(curState["id"])

    for curState in iterStates(hsm):
        for curTransition in curState["transitions"]:
            if curTransition["target"] not in knownIds:
                errors.append(f"ERROR: target state <{curTransition['target']}> of a transition of state "
                              f"<{curState['id']}> is not defined [{scxmlPath}]")

    # a callback name must have one signature: void(args) for state-changed and transition callbacks,
    # bool(args) for entering callbacks and guards, bool() for exiting callbacks
    usage = {}

    def addUsage(name, signature, role, stateId):
        usage.setdefault(name, {}).setdefault(signature, []).append(f"{role} of <{stateId}>")

    for curState in iterStates(hsm):
        for key, signature, role in [("onstate", "void(args)", "state-changed callback"),
                                     ("onentry", "bool(args)", "entering callback"),
                                     ("onexit", "bool()", "exiting callback")]:
            if key in curState:
                addUsage(curState[key], signature, role, curState["id"])
        for curTransition in curState["transitions"]:
            if "callback" in curTransition:
                addUsage(curTransition["callback"], "void(args)", "transition callback", curState["id"])
            if "condition" in curTransition:
                addUsage(curTransition["condition"][0], "bool(args)", "guard condition", curState["id"])
        for curEntry in curState.get("initial_state_transitions", []):
            if "condition" in curEntry:
                addUsage(curEntry["condition"][0], "bool(args)", "guard condition", curState["id"])

    for curName in usage:
        if len(usage[curName]) > 1:
            roles = "; ".join(f"{signature}: {', '.join(uses)}" for signature, uses in usage[curName].items())
            errors.append(f"ERROR: callback <{curName}> is used with different signatures ({roles}) [{scxmlPath}]")

    for curError in errors:
        print(curError)
    if len(errors) > 0:
        sys.exit(3)


def listIncludedFiles(path):
    # lobster-trace: HSMCPP.SWR_HSM_207
    # returns the files an SCXML file includes directly or indirectly (state src attribute, xi:include href),
    # without the file itself. Used by build systems as dependency list, so files which cannot be read or do not
    # exist are skipped here (they are reported when the code is generated).
    included = []
    pending = [os.path.normpath(path)]
    visited = set([os.path.realpath(path)])

    while len(pending) > 0:
        current = pending.pop(0)
        try:
            root = ET.parse(current).getroot()
        except (ET.ParseError, OSError, UnicodeDecodeError):
            continue

        for elem in root.iter():
            ref = None
            if (getTag(elem.tag) in ["state", "parallel"]) and ("src" in elem.attrib):
                ref = elem.attrib["src"]
            elif (getTag(elem.tag) == "include") and ("href" in elem.attrib):
                ref = elem.attrib["href"]

            if ref is not None:
                refPath = os.path.normpath(os.path.join(os.path.dirname(current), ref))
                if os.path.isfile(refPath) and (os.path.realpath(refPath) not in visited):
                    visited.add(os.path.realpath(refPath))
                    included.append(refPath)
                    pending.append(refPath)
    return included


# ==========================================================================================================
# C++ code generation
def countOffset(line):
    # lobster-exclude: generic text indentation helper
    offset = 0
    for c in line:
        if c != ' ':
            break
        offset += 1
    return offset


def generateOffset(offset):
    # lobster-exclude: generic text indentation helper
    return ' ' * offset


def list2str(listData):
    # lobster-exclude: generic list concatenation helper
    result = ""
    for item in listData:
        result += item
    return result


def applySingleVariableToLine(line, variableName, variableValue):
    # lobster-trace: HSMCPP.SWR_HSM_194
    newLine = line
    for curType in ["@", "%"]:
        curVariableID = curType + variableName + curType
        if curVariableID in newLine:
            if curVariableID != newLine.strip(' \n\r'):
                # if line contains other text besides the keyword we insert data as-is
                curVariableValue = list2str(variableValue)
                if curType == "%":
                    curVariableValue = curVariableValue.upper()
                newLine = newLine.replace(curVariableID, curVariableValue)
            else:
                # if line contains only keyword we should offset data when inserting it
                offset = generateOffset(countOffset(newLine))
                newLine = ""
                for curValue in variableValue:
                    if curType == "%":
                        curValue = curValue.upper()
                    newLine += offset + curValue + "\n"
    return newLine


def applyGenVariablesToLine(genVars, line):
    # lobster-trace: HSMCPP.SWR_HSM_194
    newLine = line

    for curVariable in genVars:
        newLine = applySingleVariableToLine(newLine, curVariable, genVars[curVariable])

    return newLine


def renderTemplate(genVars, templatePath):
    # lobster-trace: HSMCPP.SWR_HSM_178
    # lobster-trace: HSMCPP.SWR_HSM_193
    # lobster-trace: HSMCPP.SWR_HSM_195
    # the whole template is expanded in memory so that errors are found before any file is written
    result = ""
    currentBlock = None
    currentBlockVariable = None

    try:
        with open(templatePath, "r") as fileTemplate:
            templateLines = fileTemplate.readlines()
    except OSError as err:
        print(f"ERROR: can't read template [{templatePath}]: {err}")
        sys.exit(6)

    for templateLine in templateLines:
        # ~~~BLOCK:variable~~~
        # ... repeat this code for each variable value ...
        # ~~~BLOCK_END~~~
        if templateLine.startswith("~~~BLOCK:"):
            if currentBlockVariable:
                print(f"ERROR: BLOCK <{currentBlockVariable}> is not closed with BLOCK_END [{templatePath}]")
                sys.exit(6)
            currentBlockVariable = templateLine[len("~~~BLOCK:"):][:-4]
            if currentBlockVariable in genVars:
                currentBlock = []
            else:
                print(f"ERROR: BLOCK variable <{currentBlockVariable}> is not supported [{templatePath}]")
                sys.exit(6)
        elif templateLine.startswith("~~~BLOCK_END~~~"):
            if currentBlockVariable:
                blockItemIndex = 0
                for curVariableValue in genVars[currentBlockVariable]:
                    for blockLine in currentBlock:
                        blockLine = applySingleVariableToLine(blockLine, currentBlockVariable, curVariableValue)
                        blockLine = applySingleVariableToLine(blockLine, "BLOCK_ITEM_INDEX", str(blockItemIndex))
                        result += applyGenVariablesToLine(genVars, blockLine)
                    blockItemIndex += 1

                currentBlock = None
                currentBlockVariable = None
            else:
                print(f"ERROR: BLOCK_END was found, but there is no BLOCK BEGIN [{templatePath}]")
                sys.exit(6)
        elif currentBlockVariable:
            currentBlock.append(templateLine)
        else:
            result += applyGenVariablesToLine(genVars, templateLine)

    if currentBlockVariable:
        print(f"ERROR: BLOCK <{currentBlockVariable}> is not closed with BLOCK_END [{templatePath}]")
        sys.exit(6)
    return result


def writeFilesAtomically(files):
    # lobster-trace: HSMCPP.SWR_HSM_168
    # files: list of (path, text). Every text is written to a temporary file next to its destination first and
    # the destinations are replaced only when all of them were written, so a failure leaves existing files
    # unchanged and creates no empty or partial output.
    temporary = []
    try:
        for destPath, text in files:
            fd, tmpPath = tempfile.mkstemp(dir=os.path.dirname(os.path.abspath(destPath)),
                                           prefix=os.path.basename(destPath) + ".", suffix=".tmp")
            temporary.append((tmpPath, destPath))
            with os.fdopen(fd, "w") as tmpFile:
                tmpFile.write(text)
            # mkstemp creates the file private (0600); give it the mode a plain open() would use
            currentUmask = os.umask(0)
            os.umask(currentUmask)
            os.chmod(tmpPath, 0o666 & ~currentUmask)
        for tmpPath, destPath in temporary:
            os.replace(tmpPath, destPath)
        temporary = []
    except OSError as err:
        print(f"ERROR: can't write output file: {err}")
        sys.exit(7)
    finally:
        for tmpPath, _ in temporary:
            if os.path.exists(tmpPath):
                os.remove(tmpPath)


def generateFile(genVars, templatePath, destPath):
    # lobster-trace: HSMCPP.SWR_HSM_193
    writeFilesAtomically([(destPath, renderTemplate(genVars, templatePath))])


def prepareHsmcppTransitionCallbackDeclaration(funcName):
    # lobster-trace: HSMCPP.SWR_HSM_190
    return f"virtual void {funcName}(const hsmcpp::VariantVector_t& args) = 0;"


def prepareHsmcppConditionCallbackDeclaration(funcName):
    # lobster-trace: HSMCPP.SWR_HSM_190
    return f"virtual bool {funcName}(const hsmcpp::VariantVector_t& args) = 0;"


def prepareHsmcppStateCallbackDeclaration(funcName):
    # lobster-trace: HSMCPP.SWR_HSM_190
    return f"virtual void {funcName}(const hsmcpp::VariantVector_t& args) = 0;"


def prepareHsmcppStateEnterCallbackDeclaration(funcName):
    # lobster-trace: HSMCPP.SWR_HSM_190
    return f"virtual bool {funcName}(const hsmcpp::VariantVector_t& args) = 0;"


def prepareHsmcppStateExitCallbackDeclaration(funcName):
    # lobster-trace: HSMCPP.SWR_HSM_190
    return f"virtual bool {funcName}() = 0;"


def prepareRegisterTimerFunc(eventsEnum, timersEnum, timerName):
    # lobster-trace: HSMCPP.SWR_HSM_188
    return f"registerTimer(static_cast<hsmcpp::TimerID_t>({timersEnum}::{timerName}), {eventsEnum}::{TIMER_EVENT_PREFIX}{timerName});"


def prepareRegisterActionFunction(state, eventsEnum, timersEnum, trigger, actionInfo):
    # lobster-trace: HSMCPP.SWR_HSM_186
    func = ""
    if len(actionInfo['args']) > 0:
        actionTrigger = ""
        action = f"hsmcpp::StateAction::{actionInfo['action'].upper()}"
        args = ""

        if trigger == "onentry_actions":
            actionTrigger = "hsmcpp::StateActionTrigger::ON_STATE_ENTRY"
        elif trigger == "onexit_actions":
            actionTrigger = "hsmcpp::StateActionTrigger::ON_STATE_EXIT"

        for i in range(1, len(actionInfo['args'])):
            args += f", {actionInfo['args'][i]}"

        if "_TIMER" in action:
            timerName = f"{timersEnum}::{actionInfo['args'][0]}"
            func = f"(void)registerStateAction({state}, {actionTrigger}, {action}, static_cast<hsmcpp::TimerID_t>({timerName}){args});"
        else:
            eventName = f"{eventsEnum}::{actionInfo['args'][0].strip()}"
            func = f"(void)registerStateAction({state}, {actionTrigger}, {action}, {eventName}{args});"
    return func


def prepareTransitionCallbackPtr(name):
    # lobster-trace: HSMCPP.SWR_HSM_183
    return f"static_cast<{genVars['CLASS_NAME']}TransitionCallbackPtr_t>(&{genVars['CLASS_NAME']}::{name})"


def prepareTransitionConditionCallbackPtr(name):
    # lobster-trace: HSMCPP.SWR_HSM_183
    return f"static_cast<{genVars['CLASS_NAME']}TransitionConditionCallbackPtr_t>(&{genVars['CLASS_NAME']}::{name})"


def prepareStateChangedCallbackPtr(name):
    # lobster-trace: HSMCPP.SWR_HSM_185
    return f"static_cast<{genVars['CLASS_NAME']}StateChangedCallbackPtr_t>(&{genVars['CLASS_NAME']}::{name})"


def prepareStateEnterCallbackPtr(name):
    # lobster-trace: HSMCPP.SWR_HSM_185
    return f"static_cast<{genVars['CLASS_NAME']}StateEnterCallbackPtr_t>(&{genVars['CLASS_NAME']}::{name})"


def prepareStateExitCallbackPtr(name):
    # lobster-trace: HSMCPP.SWR_HSM_185
    return f"static_cast<{genVars['CLASS_NAME']}StateExitCallbackPtr_t>(&{genVars['CLASS_NAME']}::{name})"


def generateCppCode(hsm, pathHpp, pathCpp, class_name, class_suffix, template_hpp, template_cpp):
    # lobster-trace: HSMCPP.SWR_HSM_170
    # lobster-trace: HSMCPP.SWR_HSM_180
    # lobster-trace: HSMCPP.SWR_HSM_181
    # lobster-trace: HSMCPP.SWR_HSM_182
    # lobster-trace: HSMCPP.SWR_HSM_183
    # lobster-trace: HSMCPP.SWR_HSM_184
    # lobster-trace: HSMCPP.SWR_HSM_185
    # lobster-trace: HSMCPP.SWR_HSM_186
    # lobster-trace: HSMCPP.SWR_HSM_187
    # lobster-trace: HSMCPP.SWR_HSM_188
    # lobster-trace: HSMCPP.SWR_HSM_190
    # lobster-trace: HSMCPP.SWR_HSM_196
    global genVars
    pendingStates = hsm

    genVars = {"ENUM_STATES_ITEM": [],
               "ENUM_EVENTS_ITEM": set(),
               "ENUM_TIMERS_ITEM": set(),
               "CLASS_NAME": class_name + class_suffix,
               "ENUM_STATES": f"{class_name}States",
               "ENUM_EVENTS": f"{class_name}Events",
               "ENUM_TIMERS": f"{class_name}Timers",
               "INITIAL_STATE": "",
               "HSM_STATE_ACTIONS": set(),
               "HSM_STATE_ENTERING_ACTIONS": set(),
               "HSM_STATE_EXITING_ACTIONS": set(),
               "HSM_TRANSITION_ACTIONS": set(),
               "HSM_TRANSITION_CONDITIONS": set(),
               "HPP_FILE": os.path.basename(pathHpp),
               "REGISTER_STATES": [],
               "REGISTER_SUBSTATES": [],
               "REGISTER_TRANSITIONS": [],
               "REGISTER_TIMERS": [],
               "REGISTER_ACTIONS": [],
               "ENUM_STATES_GETNAME_CASES": [],
               "ENUM_EVENTS_GETNAME_CASES": []}

    for curState in hsm:
        if curState["type"] == STATETYPE_INITIAL:
            genVars['INITIAL_STATE'] = curState['id']
            break

    definedCallbacks = []

    while len(pendingStates) > 0:
        substates = []
        for curState in pendingStates:
            if "states" in curState:
                substates += curState["states"]
                # initial state must be registered first
                for genEntryPoint in [True, False]:
                    for curSubstate in curState["states"]:
                        if (genEntryPoint is False) and (curSubstate["type"] == STATETYPE_HISTORY):
                            # print(f"FOUND HISTORY: {curSubstate}")
                            historyType = ""
                            defaultTarget = ""
                            historyCallback = ""

                            if "history_type" in curSubstate:
                                if curSubstate["history_type"] == "deep":
                                    historyType = "hsmcpp::HistoryType::DEEP"
                                else:
                                    historyType = "hsmcpp::HistoryType::SHALLOW"

                            if ('transitions' in curSubstate) and (len(curSubstate['transitions']) > 0):
                                defaultTransition = curSubstate['transitions'][0]
                                defaultTarget = f", {getStateEnumValue(genVars, defaultTransition['target'])}"
                                if 'callback' in defaultTransition:
                                    if defaultTransition['callback'] not in definedCallbacks:
                                        genVars["HSM_TRANSITION_ACTIONS"].add(prepareHsmcppTransitionCallbackDeclaration(defaultTransition['callback']))
                                        definedCallbacks.append(defaultTransition['callback'])
                                    historyCallback += f", &{genVars['CLASS_NAME']}::{defaultTransition['callback']}"

                            genVars["REGISTER_SUBSTATES"].append(f"registerHistory({getStateEnumValue(genVars, curState['id'])}, " +
                                                                 f"{getStateEnumValue(genVars, curSubstate['id'])}, " +
                                                                 f"{historyType}" +
                                                                 f"{defaultTarget}" +
                                                                 f"{historyCallback});")
                        else:
                            registerSubstateFunc = "registerSubstate"
                            isInitialState = (curSubstate["type"] == STATETYPE_INITIAL)
                            initialStateConditions = []

                            if genEntryPoint is True:
                                if isInitialState is True:
                                    registerSubstateFunc = "registerSubstateEntryPoint"
                                    if "initial_state_transitions" in curSubstate:
                                        for curTransition in curSubstate['initial_state_transitions']:
                                            transitionHasCallback = ('condition' in curTransition)
                                            currentCondition = ""

                                            if 'event' in curTransition:
                                                genVars["ENUM_EVENTS_ITEM"].add(curTransition['event'])
                                                currentCondition = f", {getEventEnumValue(genVars, curTransition['event'])}"
                                            elif transitionHasCallback is True:
                                                currentCondition = f", hsmcpp::INVALID_HSM_EVENT_ID"

                                            if transitionHasCallback is True:
                                                genVars["HSM_TRANSITION_CONDITIONS"].add(prepareHsmcppConditionCallbackDeclaration(curTransition['condition'][0]))
                                                currentCondition += f", this, {prepareTransitionConditionCallbackPtr(curTransition['condition'][0])}"
                                                currentCondition += f", {curTransition['condition'][1]}"
                                            initialStateConditions.append(currentCondition)
                                else:
                                    continue
                            elif isInitialState is True:
                                continue

                            if len(initialStateConditions) > 0:
                                for condition in initialStateConditions:
                                    genVars["REGISTER_SUBSTATES"].append(f"(void){registerSubstateFunc}({getStateEnumValue(genVars, curState['id'])}, " +
                                                                         f"{getStateEnumValue(genVars, curSubstate['id'])}" +
                                                                         f"{condition});")
                            else:
                                genVars["REGISTER_SUBSTATES"].append(f"(void){registerSubstateFunc}({getStateEnumValue(genVars, curState['id'])}, " +
                                                                     f"{getStateEnumValue(genVars, curSubstate['id'])});")

            genVars["ENUM_STATES_ITEM"].append([curState['id']])
            registerCallbacks = ""

            if 'onstate' in curState:
                if curState['onstate'] not in definedCallbacks:
                    genVars["HSM_STATE_ACTIONS"].add(prepareHsmcppStateCallbackDeclaration(curState['onstate']))
                    definedCallbacks.append(curState['onstate'])
                registerCallbacks += f", {prepareStateChangedCallbackPtr(curState['onstate'])}"
            else:
                registerCallbacks += ", nullptr"

            if 'onentry' in curState:
                if curState['onentry'] not in definedCallbacks:
                    genVars["HSM_STATE_ENTERING_ACTIONS"].add(prepareHsmcppStateEnterCallbackDeclaration(curState['onentry']))
                    definedCallbacks.append(curState['onentry'])
                registerCallbacks += f", {prepareStateEnterCallbackPtr(curState['onentry'])}"
            else:
                registerCallbacks += ", nullptr"

            if 'onexit' in curState:
                genVars["HSM_STATE_EXITING_ACTIONS"].add(prepareHsmcppStateExitCallbackDeclaration(curState['onexit']))
                registerCallbacks += f", {prepareStateExitCallbackPtr(curState['onexit'])}"
            else:
                registerCallbacks += ", nullptr"

            if 'actions' in curState:
                for actionTrigger in curState['actions']:
                    for curAction in curState['actions'][actionTrigger]:
                        if '_timer' in curAction['action']:
                            genVars["ENUM_TIMERS_ITEM"].add(curAction['args'][0])
                        elif curAction['action'] == 'transition':
                            genVars["ENUM_EVENTS_ITEM"].add(curAction['args'][0].strip())
                        stateId = f"{getStateEnumValue(genVars, curState['id'])}"
                        genVars["REGISTER_ACTIONS"].append(prepareRegisterActionFunction(stateId,
                                                                                         genVars['ENUM_EVENTS'],
                                                                                         genVars['ENUM_TIMERS'],
                                                                                         actionTrigger,
                                                                                         curAction))

            if "&" in registerCallbacks:
                registerCallbacks = ", this" + registerCallbacks
            else:
                registerCallbacks = ""

            if (curState["type"] != STATETYPE_HISTORY):
                if curState["type"] == STATETYPE_FINAL:
                    if "final_event" in curState:
                        genVars["ENUM_EVENTS_ITEM"].add(curState['final_event'])
                        finalEventID = f"{getEventEnumValue(genVars, curState['final_event'])}"
                    else:
                        finalEventID = "hsmcpp::INVALID_HSM_EVENT_ID"
                    genVars["REGISTER_STATES"].append(f"registerFinalState<{genVars['CLASS_NAME']}>({getStateEnumValue(genVars, curState['id'])}, {finalEventID}{registerCallbacks});")
                else:
                    genVars["REGISTER_STATES"].append(f"registerState<{genVars['CLASS_NAME']}>({getStateEnumValue(genVars, curState['id'])}{registerCallbacks});")

                for curTransition in curState["transitions"]:
                    registerCallbacks = ""
                    genVars["ENUM_EVENTS_ITEM"].add(curTransition['event'])

                    if 'callback' in curTransition:
                        if curTransition['callback'] not in definedCallbacks:
                            genVars["HSM_TRANSITION_ACTIONS"].add(prepareHsmcppTransitionCallbackDeclaration(curTransition['callback']))
                            definedCallbacks.append(curTransition['callback'])
                        registerCallbacks += f", &{genVars['CLASS_NAME']}::{curTransition['callback']}"
                    else:
                        registerCallbacks += ", nullptr"

                    if 'condition' in curTransition:
                        genVars["HSM_TRANSITION_CONDITIONS"].add(prepareHsmcppConditionCallbackDeclaration(curTransition['condition'][0]))
                        registerCallbacks += f", {prepareTransitionConditionCallbackPtr(curTransition['condition'][0])}, {curTransition['condition'][1]}"

                    if "&" in registerCallbacks:
                        registerCallbacks = ", this" + registerCallbacks
                    else:
                        registerCallbacks = ""

                    # check if it's a self-transition
                    if curState["id"] == curTransition["target"]:
                        registerFunction = "registerSelfTransition"
                        transitionStates = f"{getStateEnumValue(genVars, curState['id'])}"
                        transitionType = f", hsmcpp::TransitionType::{curTransition['type'].upper()}_TRANSITION"
                    else:
                        registerFunction = "registerTransition"
                        transitionStates = f"{getStateEnumValue(genVars, curState['id'])}, {getStateEnumValue(genVars, curTransition['target'])}"
                        transitionType = ""

                    if len(registerCallbacks) > 0:
                        registerTemplate = f"<{genVars['CLASS_NAME']}>"
                    else:
                        registerTemplate = ""

                    genVars["REGISTER_TRANSITIONS"].append(f"{registerFunction}{registerTemplate}({transitionStates}, " +
                                                           f"{getEventEnumValue(genVars, curTransition['event'])}" +
                                                           transitionType +
                                                           registerCallbacks + ");")
        pendingStates = substates

    # at this point we can be sure that all timers were identified
    # NOTE: collections are converted to sorted lists (never iterate a set) so the output does not depend on
    # the interpreter hash randomization
    genVars["ENUM_TIMERS_ITEM"] = sorted(genVars["ENUM_TIMERS_ITEM"])

    # register timers which don't have corresponding actions, but have defined events (such timers are usually started from code)
    for curEventName in sorted(genVars["ENUM_EVENTS_ITEM"]):
        if curEventName.startswith(TIMER_EVENT_PREFIX):
            newTimerName = curEventName[len(TIMER_EVENT_PREFIX):]
            if newTimerName not in genVars["ENUM_TIMERS_ITEM"]:
                genVars["ENUM_TIMERS_ITEM"].append(newTimerName)
    genVars["ENUM_TIMERS_ITEM"].sort()

    for curTimerName in genVars["ENUM_TIMERS_ITEM"]:
        # generate 1 event per timer (most of them are probably already available since they were used somewhere in the HSM)
        genVars["ENUM_EVENTS_ITEM"].add(f"{TIMER_EVENT_PREFIX}{curTimerName}")
        genVars["REGISTER_TIMERS"].append(prepareRegisterTimerFunc(genVars["ENUM_EVENTS"], genVars["ENUM_TIMERS"], curTimerName))

    genVars["ENUM_EVENTS_ITEM"] = sorted(genVars["ENUM_EVENTS_ITEM"])

    for curName in ["HSM_STATE_ACTIONS", "HSM_STATE_ENTERING_ACTIONS", "HSM_STATE_EXITING_ACTIONS",
                    "HSM_TRANSITION_ACTIONS", "HSM_TRANSITION_CONDITIONS"]:
        genVars[curName] = sorted(genVars[curName])

    # both files are rendered before any of them is written
    textHpp = renderTemplate(genVars, template_hpp)
    textCpp = renderTemplate(genVars, template_cpp)
    writeFilesAtomically([(pathHpp, textHpp), (pathCpp, textCpp)])


# ==========================================================================================================
# Plantuml generation
def getHistoryStateName(state):
    # lobster-trace: HSMCPP.SWR_HSM_092
    stateName = ""
    if state["type"] == STATETYPE_HISTORY:
        if ('history_type' in state) and (state['history_type'] == 'deep'):
            stateName = "[H*]"
        else:
            stateName = "[H]"
    return stateName


def findState(topLevelState, stateId):
    # lobster-trace: HSMCPP.SWR_HSM_092
    resultState = None

    for curState in topLevelState:
        if stateId == curState['id']:
            resultState = curState
            break
        elif 'states' in curState:
            resultState = findState(curState['states'], stateId)

        if resultState is not None:
            break
    return resultState


def findTranstitions(topLevelState, targetStateId):
    # lobster-trace: HSMCPP.SWR_HSM_092
    transitions = {}

    for curState in topLevelState:
        if 'transitions' in curState:
            for curTransition in curState['transitions']:
                if curTransition['target'] == targetStateId:
                    if curState['id'] not in transitions:
                        transitions[curState['id']] = []
                    transitions[curState['id']].append(curTransition)
        if 'states' in curState:
            transitions = {**transitions, **findTranstitions(curState['states'], targetStateId)}
    return transitions


def isHistoryState(topLevelState, stateId):
    # lobster-trace: HSMCPP.SWR_HSM_092
    state = findState(topLevelState, stateId)
    if state is not None:
        is_history = (state["type"] == STATETYPE_HISTORY)
    else:
        is_history = False

    return is_history


def generateStatesList(states, level):
    # lobster-trace: HSMCPP.SWR_HSM_092
    statesList = ""
    offset = generateOffset(level * 4)

    for curState in states:
        if curState["type"] not in [STATETYPE_HISTORY, STATETYPE_FINAL]:
            statesList += f"{offset}state {curState['id']}\n"
    statesList += "\n"
    return statesList


def prepareTransitionHighlight(highlight, highlightColorActive, stateData, curTransition):
    # lobster-exclude: diagram highlighting is a debugger-only feature (hsmdebugger), not a scxml2gen requirement
    highlightTransition = ""
    highlightTransitionEvent = ""
    transitionArgs = ""

    if highlight and curTransition['target'] in highlight['transitions']:
        highlightInfo = highlight['transitions'][curTransition['target']]
        if highlightInfo["from"] == stateData['id']:
            if (stateData["type"] == STATETYPE_HISTORY) or (highlightInfo["event"] == curTransition['event']):
                highlightTransition = f"[#{highlightColorActive},bold]"
                highlightTransitionEvent = "**"
                if 'args' in highlightInfo:
                    transitionArgs = highlightInfo['args']

    return (highlightTransition, highlightTransitionEvent, transitionArgs)


def preparePlantumlTransition(offset, fromState, toState, curTransition, highlightTransition, highlightTransitionEvent):
    # lobster-trace: HSMCPP.SWR_HSM_092
    # lobster-trace: HSMCPP.SWR_HSM_200
    # label parts: event (absent for history default transitions), guard condition, callback
    labelParts = []
    if "event" in curTransition:
        labelParts.append(f"{highlightTransitionEvent}{curTransition['event']}{highlightTransitionEvent}")
    if "condition" in curTransition:
        labelParts.append(f"{highlightTransitionEvent}[{curTransition['condition'][0]} is {curTransition['condition'][1]}]{highlightTransitionEvent}")
    if "callback" in curTransition:
        labelParts.append(f"{highlightTransitionEvent}<{curTransition['callback']}>{highlightTransitionEvent}")

    plantumlTransition = f"{offset}{fromState} -{highlightTransition}-> {toState}"
    if len(labelParts) > 0:
        plantumlTransition += ": " + "\\n".join(labelParts)
    plantumlTransition += "\n"
    return plantumlTransition


# hightlight = {"style": {"active_state": "00FF00", "blocked_transition": "FFAA00"},
#               "active_states": ["state_3", ...],
#               "callback": {"state_1": {"onstate|onexit|onentry": False, "args": [...]}, ...},
#               "state_actions": {"state_1": "onexit|onentry"},
#               "transitions": {"parent_2": {"from": "parent_1", "event": "event_next_parent", "args": [...]}, # regular
#                               "state_4": {"from": "state_4", "event": "event_self", "args": [...]},          # self
#                               "state_3": {"from": "", "event": "event_self", "args": [...]}, ...}}           # entry
def generatePlantumlState(hsm, stateData, level, highlight=None):
    # lobster-trace: HSMCPP.SWR_HSM_202
    # lobster-trace: HSMCPP.SWR_HSM_092
    # lobster-trace: HSMCPP.SWR_HSM_200
    plantumlState = ""
    finalStates = []
    offset = generateOffset(level * 4)

    # -----------------------------------
    # Configure colors
    highlightColorActive = None
    highlightColorBlocked = None

    if (highlight is not None) and ('style' in highlight):
        if 'active_state' in highlight['style']:
            highlightColorActive = highlight['style']['active_state']
        if 'blocked_transition' in highlight['style']:
            highlightColorBlocked = highlight['style']['blocked_transition']
    if highlightColorActive is None:
        highlightColorActive = "00FF00"
    if highlightColorBlocked is None:
        highlightColorBlocked = "FFAA00"

    # -----------------------------------
    # handle initial states
    if stateData["type"] == STATETYPE_INITIAL:
        condition = ""
        highlightEntryTransition = ""
        entryTransitionArgs = ""
        if 'initial_state_transitions' in stateData:
            initialTransitions = stateData['initial_state_transitions']
        else:
            initialTransitions = [None]

        for currentEntryTransition in initialTransitions:
            condition = ""
            if currentEntryTransition is not None:
                condition = " : "
                if 'event' in currentEntryTransition:
                    condition += currentEntryTransition['event']
                if 'condition' in currentEntryTransition:
                    condition += f" [{currentEntryTransition['condition'][0]} is {currentEntryTransition['condition'][1]}]"

            if highlight and (stateData['id'] in highlight['transitions']):
                highlightEntryTransitionInfo = highlight['transitions'][stateData['id']]
                if (highlightEntryTransitionInfo["from"] == "") and \
                    (('initial_state_transitions' not in stateData) or \
                    highlightEntryTransitionInfo["event"] == stateData['initial_state_transitions']):
                    highlightEntryTransition = f"[#{highlightColorActive},bold]"
                    if "args" in highlightEntryTransitionInfo:
                        entryTransitionArgs = highlightEntryTransitionInfo['args']

            plantumlState += f"{generateOffset(level * 4)}[*] -{highlightEntryTransition}-> {stateData['id']}{condition}\n"
            if entryTransitionArgs and len(entryTransitionArgs) > 0:
                plantumlState += f"{offset}note on link\n{offset}  **Arguments:**\n\n{offset}  {entryTransitionArgs}\n{offset}end note\n"

    # -----------------------------------
    # handle substates
    if "states" in stateData:
        plantumlState += f"\n{offset}state {stateData['id']} {{\n"
        isParallel = stateData.get("parallel", False)

        if not isParallel:
            plantumlState += generateStatesList(stateData['states'], level + 1)

        for substateIndex, substate in enumerate(stateData["states"]):
            if isParallel:
                # every child of a parallel state is a concurrent region: regions are separated by "--"
                if substateIndex > 0:
                    plantumlState += f"{generateOffset((level + 1) * 4)}--\n"
                if ("states" not in substate) and (substate["type"] not in [STATETYPE_HISTORY, STATETYPE_FINAL]):
                    plantumlState += f"{generateOffset((level + 1) * 4)}state {substate['id']}\n"
            (substatePlantuml, substateFinalStates) = generatePlantumlState(hsm, substate, level + 1, highlight)
            plantumlState += substatePlantuml
            finalStates += substateFinalStates
        plantumlState += f"{offset}}}\n\n"
    elif stateData["type"] == STATETYPE_FINAL:
        finalStates = [stateData['id']]
    else:
        highlightOnEntryGroup = ""
        highlightOnEntry = ""
        highlightOnEntryActions = ""
        highlightOnExitGroup = ""
        highlightOnExit = ""
        highlightOnExitActions = ""
        highlightOnState = ""
        highlightState = False
        callbackFailedMsg = ""
        callbackArgs = ""

        if highlight:
            if stateData['id'] in highlight['active_states']:
                highlightState = True
            if stateData['id'] in highlight['state_actions']:
                if highlight['state_actions'][stateData['id']] == "onentry":
                    highlightOnEntryGroup = "**"
                    highlightOnEntryActions = "**"
                elif highlight['state_actions'][stateData['id']] == "onexit":
                    highlightOnExitGroup = "**"
                    highlightOnExitActions = "**"
            if stateData['id'] in highlight['callback']:
                # highlightState = True
                stateHighlightInfo = highlight['callback'][stateData['id']]
                if "onentry" in stateHighlightInfo:
                    highlightOnEntryGroup = "**"
                    highlightOnEntry = "**"
                    if stateHighlightInfo["onentry"] is False:
                        callbackFailedMsg = stateData['onentry']
                if "onexit" in stateHighlightInfo:
                    highlightOnExitGroup = "**"
                    highlightOnExit = "**"
                    if stateHighlightInfo["onexit"] is False:
                        callbackFailedMsg = stateData['onexit']
                if "onstate" in stateHighlightInfo:
                    highlightOnState = "**"
                    if stateHighlightInfo["onstate"] is False:
                        callbackFailedMsg = stateData['onstate']
                if 'args' in stateHighlightInfo:
                    callbackArgs = stateHighlightInfo['args']

        # Gather state actions
        onEntryActions = ""
        onExitActions = ""
        if "actions" in stateData:
            for curActionTrigger in stateData['actions']:
                for curAction in stateData['actions'][curActionTrigger]:
                    actionDescription = f"{curAction['action']}{curAction['args']}"
                    if curActionTrigger == "onentry_actions":
                        onEntryActions += f"{offset}{stateData['id']} : {highlightOnEntryActions}- {actionDescription}{highlightOnEntryActions}\n"
                    elif curActionTrigger == "onexit_actions":
                        onExitActions += f"{offset}{stateData['id']} : {highlightOnExitActions}- {actionDescription}{highlightOnExitActions}\n"

        plantumlOnState = ""
        plantumlOnEntry = ""
        plantumlOnExit = ""

        if "onstate" in stateData:
            plantumlOnState += f"{offset}{stateData['id']} : {highlightOnState}{stateData['onstate']}{highlightOnState}\n"

        if ("onentry" in stateData) or (len(onEntryActions) > 0):
            plantumlOnEntry += f"{offset}{stateData['id']} : {highlightOnEntryGroup}<on entry>{highlightOnEntryGroup}\n"
            if "onentry" in stateData:
                plantumlOnEntry += f"{offset}{stateData['id']} : {highlightOnEntry}- {stateData['onentry']}{highlightOnEntry}\n"
            if len(onEntryActions) > 0:
                plantumlOnEntry += onEntryActions

        if ("onexit" in stateData) or (len(onExitActions) > 0):
            plantumlOnExit += f"{offset}{stateData['id']} : {highlightOnExitGroup}<on exit>{highlightOnExitGroup}\n"
            if "onexit" in stateData:
                plantumlOnExit += f"{offset}{stateData['id']} : {highlightOnExit}- {stateData['onexit']}{highlightOnExit}\n"
            if len(onExitActions) > 0:
                plantumlOnExit += onExitActions

        # combine state description
        plantumlState += "\n"
        plantumlState += plantumlOnState
        if (len(plantumlOnEntry) > 0) and (len(plantumlOnState) > 0):
            plantumlState += f"{offset}{stateData['id']} : \n"
        plantumlState += plantumlOnEntry
        if ((len(plantumlOnEntry) > 0) or (len(plantumlOnState) > 0)) and (len(plantumlOnExit) > 0):
            plantumlState += f"{offset}{stateData['id']} : \n"
        plantumlState += plantumlOnExit

        if highlightState and (stateData["type"] != STATETYPE_HISTORY):
            if len(callbackFailedMsg) > 0:
                plantumlState += f"{offset}state \"**{stateData['id']}**\" as {stateData['id']} #{highlightColorBlocked}\n"
                plantumlState += f"note left of {stateData['id']} : " \
                                 f"**Transition blocked**\\n{callbackFailedMsg}() returned FALSE"
                if len(callbackArgs) > 0:
                    plantumlState += f"\\n\\n**Arguments**\\n\\n{callbackArgs}"
                plantumlState += "\n"
            else:
                plantumlState += f"{offset}state \"**{stateData['id']}**\" as {stateData['id']} #{highlightColorActive}\n"
                if callbackArgs and len(callbackArgs) > 0:
                    plantumlState += f"note left of {stateData['id']} : **Arguments**\\n\\n{callbackArgs}\n"

    # highlighting transition targets must be done AFTER state is fully defined (since transitions can appear earlier)
    # but skip self transitions since in this case state will be active
    if highlight \
            and (stateData["type"] != STATETYPE_HISTORY) \
            and (stateData['id'] in highlight['transitions']) \
            and (stateData['id'] != highlight['transitions'][stateData['id']]["from"]):
        plantumlState += f"{offset}state {stateData['id']} ##[dotted]{highlightColorActive}\n"

    # -----------------------------------
    # handle transitions
    if stateData["type"] == STATETYPE_HISTORY:
        historyTransitions = findTranstitions(hsm, stateData['id'])

        # render incomming history transitions
        for fromState in historyTransitions:
            for curTransition in historyTransitions[fromState]:
                (highlightTransition, highlightTransitionEvent, transitionArgs) = prepareTransitionHighlight(highlight,
                                                                                                             highlightColorActive,
                                                                                                             findState(hsm, fromState),
                                                                                                             curTransition)
                plantumlState += preparePlantumlTransition(offset, fromState, getHistoryStateName(stateData),
                                                           curTransition, highlightTransition, highlightTransitionEvent)

    for curTransition in stateData["transitions"]:
        (highlightTransition, highlightTransitionEvent, transitionArgs) = prepareTransitionHighlight(highlight,
                                                                                                     highlightColorActive,
                                                                                                     stateData,
                                                                                                     curTransition)
        # render transition
        if stateData["type"] == STATETYPE_HISTORY:
            plantumlState += preparePlantumlTransition(offset, getHistoryStateName(stateData), curTransition['target'],
                                                       curTransition, highlightTransition, highlightTransitionEvent)
        elif isHistoryState(hsm, curTransition['target']) is False:
            plantumlState += preparePlantumlTransition(offset, stateData['id'], curTransition['target'],
                                                       curTransition, highlightTransition, highlightTransitionEvent)

        if transitionArgs and len(transitionArgs) > 0:
            plantumlState += f"{offset}note on link\n{offset}  **Arguments:**\n\n{offset}  {transitionArgs}\n{offset}end note\n"
    return (plantumlState, finalStates)


def generatePlantumlInMemory(hsm, left2right=False, highlight=None):
    # lobster-trace: HSMCPP.SWR_HSM_092
    # lobster-trace: HSMCPP.SWR_HSM_165
    plantuml = "@startuml\n\n"
    if left2right is True:
        plantuml += "left to right direction\n\n"
    finalStates = []

    plantuml += generateStatesList(hsm, 0)

    for curState in hsm:
        (statePlantuml, stateFinalStates) = generatePlantumlState(hsm, curState, 0, highlight)
        plantuml += statePlantuml
        finalStates += stateFinalStates

    for finalID in finalStates:
        plantuml = plantuml.replace(f"--> {finalID}", "--> [*]")

    plantuml += "\n@enduml"
    return plantuml


def generatePlantuml(hsm, dest, left2right=False, highlight=None):
    # lobster-trace: HSMCPP.SWR_HSM_092
    plantuml = generatePlantumlInMemory(hsm, left2right, highlight)

    writeFilesAtomically([(dest, plantuml)])

# ==========================================================================================================
# Public API
def generate_code(scxmlPath, dest_dir, class_name, class_suffix, template_hpp=None, template_cpp=None, dest_hpp=None, dest_cpp=None):
    # lobster-trace: HSMCPP.SWR_HSM_164
    # lobster-trace: HSMCPP.SWR_HSM_166
    print(f"[scxml2gen] Loading [{scxmlPath}] ...")
    hsm = parseScxml(scxmlPath)

    if hsm is not None:
        validateModel(hsm, scxmlPath)
        print("[scxml2gen] Generating code...")

        if dest_hpp is None:
            destHpp = f"{dest_dir}/{class_name}{class_suffix}.hpp"
        else:
            destHpp = dest_hpp

        if dest_cpp is None:
            destCpp = f"{dest_dir}/{class_name}{class_suffix}.cpp"
        else:
            destCpp = dest_cpp

        if template_hpp is None:
            template_hpp = "./template.hpp"
        if template_cpp is None:
            template_cpp = "./template.cpp"

        generateCppCode(hsm, destHpp, destCpp, class_name, class_suffix, template_hpp, template_cpp)
    else:
        print(f"[scxml2gen] ERROR: failed to parse SCXML: [{scxmlPath}]")
        sys.exit(2)


def generate_diagram(scxmlPath, out, left2right):
    # lobster-trace: HSMCPP.SWR_HSM_165
    # lobster-trace: HSMCPP.SWR_HSM_166
    print(f"[scxml2gen] Loading [{scxmlPath}] ...")
    hsm = parseScxml(scxmlPath)

    if hsm is not None:
        validateModel(hsm, scxmlPath)
        print(f"[scxml2gen] Generating PlantUML...")
        generatePlantuml(hsm, out, left2right)
    else:
        print(f"[scxml2gen] ERROR: failed to parse SCXML: [{scxmlPath}]")
        sys.exit(2)

# ==========================================================================================================
# MAIN
if __name__ == "__main__":
    # CMD ARGUMENTS
    parser = argparse.ArgumentParser(description='State machine code/diagram generator')
    argsGenType = parser.add_mutually_exclusive_group(required=True)
    argsGenType.add_argument('-code', action="store_true", help='generate C++ code based on hsmcpp library. '
                                                                'Supported arguments: '
                                                                '-class_name, -class_suffix, -template_hpp, -template_cpp, -dest_hpp, -dest_cpp, -dest_dir')
    argsGenType.add_argument('-plantuml', action="store_true", help='generate plantuml state diagram. '
                                                                    'Supported arguments: -out')

    parser.add_argument('-scxml', '-s', type=str, required=True, help='path to state machine in SCXML format')
    parser.add_argument('-class_name', '-c', type=str, help='class name used in generated code')
    parser.add_argument('-class_suffix', '-cs', type=str, default="Base",
                        help='suffix to append to class name (default: Base)')
    parser.add_argument('-template_hpp', '-thpp', type=str, help='path to HPP template file')
    parser.add_argument('-template_cpp', '-tcpp', type=str, help='path to CPP template file')
    parser.add_argument('-dest_hpp', '-dhpp', type=str,
                        help='path to file in which to store generated HPP content (default: ClassSuffixBase.hpp)')
    parser.add_argument('-dest_cpp', '-dcpp', type=str,
                        help='path to file in which to store generated CPP content (default: ClassSuffixBase.cpp)')
    parser.add_argument('-dest_dir', '-d', type=str,
                        help='path to folder where to store generated files (ignored if -dest_hpp and -dest_cpp are provided)')

    parser.add_argument('-print_deps', action="store_true",
                        help='only print the SCXML files included (directly or indirectly) by -scxml, one path per line, '
                             'and exit (used by the CMake integration to track dependencies)')
    parser.add_argument('-left2right', '-l2r', action="store_true", help='generate Plantuml diagram with left to right layout (only for -plantuml)')
    parser.add_argument('-out', '-o', type=str, help='path for storing generated Plantuml file (only for -plantuml)')

    args = parser.parse_args()

    if args.print_deps:
        for curFile in listIncludedFiles(args.scxml):
            print(os.path.abspath(curFile))
        sys.exit(0)

    if args.code:
        if (args.scxml is None) or (args.class_name is None) or (args.template_hpp is None) or (
                args.template_cpp is None):
            print("ERROR: scxml, class_name, template_hpp or template_cpp was not provided")
            sys.exit(1)
        if ((args.dest_hpp is None) and (args.dest_cpp is not None)) or (
                (args.dest_hpp is not None) and (args.dest_cpp is None)):
            print("ERROR: both dest_cpp and dest_hpp must be provided")
            sys.exit(1)
        if (args.dest_hpp is None) and (args.dest_cpp is None) and (args.dest_dir is None):
            print("ERROR: destination was not provided")
            sys.exit(1)
    elif args.plantuml:
        if args.out is None:
            print("ERROR: -out option was not specified")
            sys.exit(1)

    # ==========================================================================================================
    if args.code:
        generate_code(args.scxml, args.dest_dir, args.class_name, args.class_suffix, args.template_hpp, args.template_cpp, args.dest_hpp, args.dest_cpp)
    elif args.plantuml:
        generate_diagram(args.scxml, args.out, args.left2right)
    else:
        print("ERROR: must specify -code or -plantuml")
        sys.exit(1)