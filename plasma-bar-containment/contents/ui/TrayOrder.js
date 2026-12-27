// SPDX-License-Identifier: GPL-3.0-or-later
.pragma library

// The order a bar's tray shows its symbols in. Plasma sorts them itself and
// has no setting for it; the bar draws each in another's place instead. A
// symbol is known by its item's id, the second of two alike by "id#2".

function keys(ids) {
    const met = ({})
    return ids.map(function(id) {
        met[id] = (met[id] || 0) + 1
        return met[id] > 1 ? id + "#" + met[id] : id
    })
}

// Those shown (`shown`, as Plasma has them) in the order that was `asked`;
// what that does not name stays where Plasma has it.
function arranged(shown, asked) {
    const known = asked.filter(function(key, k) { return shown.includes(key) && asked.indexOf(key) === k })
    let next = 0
    return shown.map(function(key) { return known.includes(key) ? known[next++] : key })
}

// `order` with `key` in the place `at` of it.
function moved(order, key, at) {
    const rest = order.filter(function(own) { return own !== key })
    rest.splice(Math.max(0, Math.min(rest.length, at)), 0, key)
    return rest
}

// What to keep of an order that was made by hand: with those not shown now,
// each after the one it stood behind before.
function kept(order, asked) {
    const all = order.slice()
    asked.forEach(function(key, k) {
        if (all.includes(key)) return
        let before = k - 1
        while (before >= 0 && !all.includes(asked[before])) --before
        all.splice(before < 0 ? 0 : all.indexOf(asked[before]) + 1, 0, key)
    })
    return all
}
