class ID {
    static _IDs = {};
    static next(s) {
        if (!this._IDs[s]) {
            this._IDs[s] = {
                current: Number.MIN_SAFE_INTEGER,
                ids: new Set(),
                next() {
                    const id = this.current++;
                    if (this.current > Number.MAX_SAFE_INTEGER) this.current = Number.MIN_SAFE_INTEGER;
                    this.ids.add(id);
                    return id;
                },
                remove(id) {
                    this.ids.delete(id);
                }
            }
        }
        return this._IDs[s].next();
    }
    static _get(s) {
        return this._IDs[s];
    }
    static remove(s, id) {
        const obj = this._get(s);
        if (obj) {
            obj.remove(id);
        }
    }

}

module.exports = { ID };