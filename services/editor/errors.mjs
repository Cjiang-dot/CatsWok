// Model code carries stable identifiers. Only catalog text and explicit values
// (such as a layer name) cross the boundary into the browser interface.
export class EditorError extends Error {
    constructor(code,...values) {
        super(code);
        this.code = code;
        this.values = values;
    }
}

const browserErrors = new Map([
    ["NotAllowedError","permission"], ["SecurityError","permission"],
    ["NotReadableError","readFailed"], ["NotFoundError","readFailed"],
    ["QuotaExceededError","storageFull"], ["NetworkError","offline"]
]);

export function asError(error,fallback = "unexpected") {
    if (error instanceof EditorError) return error;
    const result = new EditorError(browserErrors.get(error?.name) ?? fallback);
    result.cause = error;
    return result;
}

export function errorText(messages,error) {
    const {code,values} = asError(error);
    const template = Object.prototype.hasOwnProperty.call(messages,code) ? messages[code] : messages.unexpected;
    return template.replace(/\{(\d+)\}/g,(_,i) => {
        const value = values[i];
        return value instanceof EditorError ? errorText(messages,value) : String(value);
    });
}
